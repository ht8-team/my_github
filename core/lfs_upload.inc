// The upload set is derived exclusively from the immutable tip and the refs
// advertised for this push. Never enumerate the cache, index or working files.
namespace {
struct OutgoingLfs {
    std::string path,commit;
    uint64_t bytes=0;
    Json actions;
};
using OutgoingObjects=std::map<std::string,OutgoingLfs>;
void checkPushCancel(const GitHttp& http) {
    require(!http.progress.cancel,"已取消 LFS 传输，未推送 Git 引用");
}
OutgoingObjects outgoingPointers(git_repository* repo,git_remote* server,GitHttp& http,const git_oid& tip) {
    Handle<git_revwalk,git_revwalk_free> walk;
    check(git_revwalk_new(walk.out(),repo));
    check(git_revwalk_push(walk,&tip));
    const git_remote_head** heads=nullptr;
    size_t count=0;
    check(git_remote_ls(&heads,&count,server),"无法核对远端提交范围");
    for(size_t i=0;i<count;++i) {
        if(git_oid_is_zero(&heads[i]->oid))continue;
        auto rc=git_revwalk_hide(walk,&heads[i]->oid);
        if(rc!=GIT_ENOTFOUND && rc!=GIT_EINVALIDSPEC && rc!=GIT_EPEEL)check(rc);
    }
    Handle<git_odb,git_odb_free> odb;
    check(git_repository_odb(odb.out(),repo));
    OutgoingObjects objects;
    git_diff_options opts=GIT_DIFF_OPTIONS_INIT;
    opts.flags=GIT_DIFF_SKIP_BINARY_CHECK|GIT_DIFF_INCLUDE_TYPECHANGE;
    git_oid id{};
    while(true) {
        checkPushCancel(http);
        auto rc=git_revwalk_next(&id,walk);
        if(rc==GIT_ITEROVER)break;
        check(rc,"无法确认待推送的提交范围");
        Commit commit,parent;
        Tree tree,before;
        check(git_commit_lookup(commit.out(),repo,&id));
        check(git_commit_tree(tree.out(),commit));
        // Every parent not known to the server is visited separately. Comparing
        // against one parent also captures changes made by conflict resolution.
        if(git_commit_parentcount(commit)) {
            check(git_commit_parent(parent.out(),commit,0),"缺少父提交，无法核对 LFS 推送范围");
            check(git_commit_tree(before.out(),parent));
        }
        Handle<git_diff,git_diff_free> diff;
        check(git_diff_tree_to_tree(diff.out(),repo,before,tree,&opts),"无法读取待推送文件");
        for(size_t i=0;i<git_diff_num_deltas(diff);++i) {
            checkPushCancel(http);
            auto& file=git_diff_get_delta(diff,i)->new_file;
            if(!ordinaryMode(file.mode))continue;
            size_t bytes=0;
            git_object_t type{};
            check(git_odb_read_header(&bytes,&type,odb,&file.id),"无法核对待推送的 Git 对象");
            if(type!=GIT_OBJECT_BLOB || bytes<120 || bytes>=1024)continue;
            Handle<git_blob,git_blob_free> blob;
            check(git_blob_lookup(blob.out(),repo,&file.id));
            std::string_view text(static_cast<const char*>(git_blob_rawcontent(blob)),bytes);
            auto pointer=lfsPointer(text);
            if(!pointer || !pointer->size)continue;
            auto item=objects.try_emplace(pointer->oid,OutgoingLfs{file.path,oid(&id),pointer->size});
            require(item.first->second.bytes==pointer->size,"待推送的 LFS 指针大小不一致");
        }
    }
    return objects;
}
void findMissing(GitHttp& http,OutgoingObjects& objects) {
    auto next=objects.begin();
    while(next!=objects.end()) {
        checkPushCancel(http);
        Json rows=Json::array();
        std::set<std::string> batch;
        while(next!=objects.end() && batch.size()<100) {
            rows.push_back({{"oid",next->first},{"size",next->second.bytes}});
            batch.insert(next++->first);
        }
        Json request={{"operation","upload"},{"ref",{{"name",http.ref}}},{"hash_algo","sha256"},
                      {"transfers",Json::array({"basic"})},{"objects",std::move(rows)}};
        LfsSink sink{http.progress,4*1024*1024};
        lfsRequest(http,http.url+"/info/lfs/objects/batch",sink,request.dump(),LfsMethod::batch);
        auto reply=Json::parse(sink.response);
        auto& replies=reply.at("objects");
        require(reply.value("transfer","basic")=="basic" && reply.value("hash_algo","sha256")=="sha256" &&
                replies.is_array() && replies.size()==batch.size(),"LFS 上传列表不完整");
        for(auto& row:replies) {
            auto id=row.at("oid").get<std::string>();
            require(batch.erase(id)==1,"LFS 上传列表包含未知或重复对象");
            auto& object=objects.at(id);
            require(!row.contains("error"),"远端拒绝 LFS 上传，请检查仓库权限和配额");
            require(row.at("size").is_number_unsigned() && row.at("size")==object.bytes,"LFS 上传大小与指针不符");
            // An omitted action set means the server already has this object.
            if(!row.contains("actions"))continue;
            auto& actions=row.at("actions");
            lfsActionUrl(http,actions.at("upload"));
            if(actions.contains("verify"))lfsActionUrl(http,actions.at("verify"));
            object.actions=std::move(actions);
        }
    }
}
void uploadObject(git_repository* repo,GitHttp& http,const std::string& hash,const OutgoingLfs& object) {
    File cache;
    require(cache.open(objectPath(repo,hash,false),GENERIC_READ),"找不到待上传的 LFS 原件，请先补齐缓存");
    LARGE_INTEGER length{};
    require(GetFileSizeEx(cache.h,&length) && uint64_t(length.QuadPart)==object.bytes &&
            readFile(cache,nullptr,&http.progress.cancel).hash==hash,"LFS 缓存校验失败，未推送 Git 引用");
    // Retain the same read-only handle across validation and PUT. Writers and
    // replacement are denied until the server has consumed the original.
    require(SetFilePointerEx(cache.h,{},nullptr,FILE_BEGIN)!=FALSE,"无法定位 LFS 原件");
    auto& put=object.actions.at("upload");
    LfsSource source{http.progress,cache,object.bytes};
    LfsSink response{http.progress,1024*1024};
    lfsRequest(http,lfsActionUrl(http,put),response,"",LfsMethod::upload,put.value("header",Json::object()),&source);
    require(!source.remaining,"LFS 上传未完成，请重新核对缓存");
    if(object.actions.contains("verify")) {
        auto& verify=object.actions.at("verify");
        Json body={{"oid",hash},{"size",object.bytes}};
        LfsSink receipt{http.progress,1024*1024};
        lfsRequest(http,lfsActionUrl(http,verify),receipt,body.dump(),LfsMethod::verify,verify.value("header",Json::object()));
    }
}
}
void uploadLfs(git_repository* repo,git_remote* server,GitHttp& http,const git_oid& oldTip,
               const std::string& commit,const std::function<void()>& recheck) {
    git_oid tip{};
    check(git_oid_fromstr(&tip,commit.c_str()));
    if(!git_oid_is_zero(&oldTip)) {
        if(git_oid_equal(&oldTip,&tip))return;
        require(git_graph_descendant_of(repo,&tip,&oldTip)==1,"远端分支已变化，请先抓取并合入远端提交");
    }
    auto& progress=http.progress;
    progress.lfsScanning=true;
    auto objects=outgoingPointers(repo,server,http,tip);
    if(objects.empty()){progress.lfsScanning=false;return;}
    auto validate=[&] {
        checkPushCancel(http);
        recheck();
        Handle<git_repository,git_repository_free> fresh;
        check(git_repository_open_ext(fresh.out(),git_repository_workdir(repo),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
        worktree::Index index;
        check(git_repository_index(index.out(),fresh));
        require(standardLfsOrigin(fresh,index),"请使用仓库配置的 Git LFS 工具推送");
        Handle<git_config,git_config_free> config;
        check(git_repository_config_snapshot(config.out(),fresh));
        const char* value=nullptr;
        for(auto key:{"lfs.pushurl","remote.origin.lfspushurl","remote.lfspushdefault"})
            require(git_config_get_string(&value,config,key)==GIT_ENOTFOUND,"请使用仓库配置的 LFS 上传地址");
    };
    validate();
    findMissing(http,objects);
    Json files=Json::array();
    uint64_t total=0;
    for(const auto& [hash,object]:objects) {
        if(object.actions.is_null())continue;
        require(object.bytes<=5ULL*1024*1024*1024,"待上传原件超过 5 GiB");
        File cache;
        LARGE_INTEGER size{};
        if(!cache.open(objectPath(repo,hash,false),GENERIC_READ) || !GetFileSizeEx(cache.h,&size) ||
           uint64_t(size.QuadPart)!=object.bytes)
            throw std::runtime_error("缺少完整的 LFS 缓存，未推送："+object.path+" · "+hash.substr(0,12));
        files.push_back({{"path",object.path},{"commit",object.commit},{"bytes",object.bytes},{"sha256",hash}});
        total+=object.bytes;
    }
    progress.lfsScanning=false;
    if(!files.empty()) {
        Json plan={{"files",std::move(files)},{"bytes",total},{"ref",http.ref},{"tip",commit},{"created",http.firstPush}};
        require(progress.confirmLfs && progress.confirmLfs(plan),"已取消上传，未推送 Git 引用");
        validate();
        progress.lfsTotal=unsigned(plan.at("files").size());
        for(const auto& [hash,object]:objects) {
            if(object.actions.is_null())continue;
            checkPushCancel(http);
            uploadObject(repo,http,hash,object);
            ++progress.lfsSent;
        }
    }
    validate();
}
