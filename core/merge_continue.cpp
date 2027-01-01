#include "merge.hpp"
#include "worktree_win.hpp"
#include "rebase_state_win.hpp"
#include "pick_state_win.hpp"
#include <sstream>
#include <array>

namespace mygh::gitdetail {
using namespace worktree;
namespace {
struct Source {
    git_oid id{};
    int count=0;
    static int read(const git_oid* id,void* context) {
        auto& self=*static_cast<Source*>(context);
        self.id=*id;++self.count;return 0;
    }
};
std::string mergeHead(git_repository* repo,const Json& version) {
    require(!version.value("detached",false) && !version.value("head","").empty() &&
        git_repository_state(repo)==GIT_REPOSITORY_STATE_MERGE,"只能继续当前本地分支上的普通合并");
    auto dir=fs::u8path(git_repository_path(repo));
    require(!fs::exists(dir/"MERGE_AUTOSTASH") && !fs::exists(dir/"sequencer") &&
        !fs::exists(dir/"rebase-merge") && !fs::exists(dir/"rebase-apply"),
        "请在发起操作的工具中继续自动搁置、变基或批量操作");
    for(auto name:{"BISECT_LOG","CHERRY_PICK_HEAD","REVERT_HEAD","MERGE_RR"})
        require(!fs::exists(dir/name),"合并涉及其他 Git 操作或冲突复用，请在原工具中完成");
    Source src;
    check(git_repository_mergehead_foreach(repo,Source::read,&src),"无法读取合并来源");
    require(src.count==1,"多个来源的合并请在原工具中完成");
    git_oid before{};
    require(!git_reference_name_to_id(&before,repo,"ORIG_HEAD") && oid(&before)==version.value("head","") &&
        !git_oid_equal(&before,&src.id) && git_graph_descendant_of(repo,&before,&src.id)==0,
        "原分支已变化或来源已合入，请在原工具中核对");
    Commit other;
    check(git_commit_lookup(other.out(),repo,&src.id),"找不到合并来源");
    return oid(&src.id);
}
std::string mergeMessage(git_repository* repo) {
    auto path=fs::u8path(git_repository_path(repo))/"MERGE_MSG";
    File file;
    require(file.open(path,GENERIC_READ),"找不到原合并说明");
    auto bytes=file.read(1024*1024);
    std::string raw(bytes.begin(),bytes.end());
    require(raw.find('\0')==raw.npos,"合并说明不是普通文本");
    std::istringstream lines(raw);
    std::string message,line;
    while(std::getline(lines,line)) {
        if(line.ends_with('\r'))line.pop_back();
        if(!line.starts_with('#'))message+=line+"\n";
    }
    while(message.ends_with('\n'))message.pop_back();
    require(!message.empty() && MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,message.data(),int(message.size()),nullptr,0),
        "请在原工具中核对合并说明");
    return message;
}
bool editable(const Json& data) {
    if(!data.is_binary())return false;
    auto& bytes=data.get_binary();
    return bytes.empty() || (bytes.size()<=512*1024 && std::find(bytes.begin(),bytes.end(),0)==bytes.end() &&
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,reinterpret_cast<const char*>(bytes.data()),int(bytes.size()),nullptr,0));
}
void verifyOthers(git_index* original,git_index* copy,const std::string& path,const Json& target) {
    size_t count=target.is_null()?0:1;
    for(size_t i=0;i<git_index_entrycount(original);++i) {
        auto e=git_index_get_byindex(original,i);
        if(path==e->path)continue;
        auto other=git_index_get_bypath(copy,e->path,GIT_INDEX_ENTRY_STAGE(e));
        require(other && std::string_view(other->path)==e->path && other->mode==e->mode &&
            git_oid_equal(&other->id,&e->id),"此操作会影响其他暂存文件或冲突");
        ++count;
    }
    require(count==git_index_entrycount(copy) && indexed(copy,path)==target,"暂存区路径发生冲突");
}
struct MergeMetadata {
    std::string stamp;
    // Pin exactly the files we reviewed. The generic libgit2 cleanup also
    // clears unrelated operations and does not remove Git's AUTO_MERGE tree.
    std::array<File,4> state;
    explicit MergeMetadata(git_repository* repo,const std::string& head,bool apply) {
        const char* names[]={"MERGE_HEAD","MERGE_MSG","MERGE_MODE","AUTO_MERGE"};
        auto dir=fs::u8path(git_repository_path(repo));
        for(size_t i=0;i<state.size();++i) {
            bool found=state[i].open(dir/names[i],GENERIC_READ|(apply?DELETE:0));
            require(found || i>=2,"合并状态已变化，请刷新");
        }
        size_t budget=2*1024*1024;
        for(auto& file:state) {
            if(file.h==INVALID_HANDLE_VALUE){stamp+="-";continue;}
            auto bytes=file.read(budget);budget-=bytes.size();
            if(&file==&state[0]) {
                std::string id(bytes.begin(),bytes.end());
                require(id==head || id==head+"\n" || id==head+"\r\n","合并来源已变化，请刷新");
            }
            stamp+=fingerprint(bytes);
        }
    }
    bool clear() {
        FILE_DISPOSITION_INFO remove{TRUE};
        for(auto& file:state)if(file.h!=INVALID_HANDLE_VALUE &&
            !SetFileInformationByHandle(file.h,FileDispositionInfo,&remove,sizeof remove))return false;
        return true;
    }
};
Json finish(git_repository* repo,git_commit* tip,git_index* index,git_transaction* tx,const Json& version,
            const Json& q,const std::string& head) {
    require(!git_index_has_conflicts(index),"仍有文件冲突，请逐个解决");
    require(q.at("originalMessage")==mergeMessage(repo),"原合并说明已变化，请刷新");
    Handle<git_signature,git_signature_free> signature;
    validateCommit(signature,repo,q);
    git_oid incoming{},treeId{},id{};
    check(git_oid_fromstr(&incoming,head.c_str()));
    Commit source;Tree tree;
    check(git_commit_lookup(source.out(),repo,&incoming));
    check(git_index_write_tree_to(&treeId,index,repo),"无法读取待提交的暂存区");
    check(git_tree_lookup(tree.out(),repo,&treeId));
    const git_commit* parents[]={tip,source.ptr};
    check(git_commit_create(&id,repo,nullptr,signature,signature,nullptr,q.value("message","").c_str(),tree,2,parents),
        "无法创建合并提交");
    auto ref="refs/heads/"+version.value("branch","");
    check(git_transaction_set_target(tx,ref.c_str(),&id,signature,"MyGitHub: finish merge"));
    verifyHead(repo,version);
    require(mergeHead(repo,version)==head && mergeMessage(repo)==q.value("originalMessage",""),"合并信息已变化，请刷新");
    MergeMetadata metadata(repo,head,true);
    check(git_transaction_commit(tx),"无法更新当前分支，请刷新");
    Json result={{"commit",oid(&id)}};
    if(!metadata.clear())
        result["warning"]="提交已创建，清理合并状态失败。请在原工具中核对，切勿重复提交。";
    return result;
}
}

Json pendingMerge(git_repository* repo,git_index* index,const Json& version,Json& rows) {
    if(git_repository_state(repo)==GIT_REPOSITORY_STATE_NONE && !git_index_has_conflicts(index))return nullptr;
    bool rebasing=ExternalRebase::active(repo),picking=ExternalPick::active(repo);
    std::set<std::string> paths;
    for(size_t i=0;i<git_index_entrycount(index);++i) {
        auto e=git_index_get_byindex(index,i);
        if(GIT_INDEX_ENTRY_STAGE(e))paths.insert(e->path);
    }
    for(const auto& name:paths) {
        auto ours=git_index_get_bypath(index,name.c_str(),2);
        auto theirs=git_index_get_bypath(index,name.c_str(),3);
        auto base=git_index_get_bypath(index,name.c_str(),1);
        auto detail=!ours && !theirs?"路径冲突":!ours?(rebasing?"新基底已删除":"当前分支已删除"):
            !theirs?(rebasing?"重放提交已删除":picking?"拣选提交已删除":"来源分支已删除"):
            !base?"双方新增":"双方修改";
        rows.push_back({{"title",name},{"path",name},{"staged",false},{"kind","冲突"},
            {"conflict",true},{"next",nullptr},{"detail",detail}});
    }
    Json state={{"remaining",paths.size()}};
    try {
        if(rebasing) {
            state["externalRebase"]=true;
            ExternalRebase step;
            step.read(repo,version);
            state["head"]=step.metadata.at("source");
            state["rebaseState"]=std::move(step.metadata);
        } else if(picking) {
            state["externalPick"]=true;
            ExternalPick pick;
            pick.read(repo,version);
            state["head"]=pick.metadata.at("source");
            state["pickState"]=std::move(pick.metadata);
        } else {
            state["head"]=mergeHead(repo,version);
            state["message"]=mergeMessage(repo);
        }
    } catch(const std::exception& e) {state["blocked"]=e.what();}
    return state;
}

Json continueMerge(git_repository* repo,git_index* index,git_commit* tip,const Json& version,const Json& q) {
    auto op=q.value("op","");
    bool apply=op=="resolveMergeFile" || op=="finishMerge" || op=="abortMerge";
    require(q.at("version")==version,"分支或暂存区已变化，请刷新");
    ExternalRebase step;
    ExternalPick pick;
    bool rebasing=ExternalRebase::active(repo),picking=ExternalPick::active(repo);
    bool queue=op=="externalRebaseQueue" || op=="externalPickQueue";
    // A stopped sequence owns its commits and state files. Even a stale
    // request must never fall through to ordinary merge completion or abort.
    require(q.contains("pickState")==picking && q.contains("rebaseState")==rebasing,
            "外部 Git 操作已变化，请刷新后重新核对");
    const auto& metadata=picking?pick.metadata:step.metadata;
    if(rebasing || picking) {
        require(op=="diff" || op=="mergeFilePreview" || op=="resolveMergeFile" ||
                op==(picking?"externalPickQueue":"externalRebaseQueue"),
                picking?"外部拣选须由发起工具继续或中止":"外部变基须由发起工具继续或中止");
        std::vector<RebaseInstruction> steps;
        if(picking)pick.read(repo,version,queue?&steps:nullptr);
        else step.read(repo,version,queue?&steps:nullptr);
        require(q.at(picking?"pickState":"rebaseState")==metadata,
                picking?"拣选步骤或队列已变化，请刷新":"变基步骤或队列已变化，请刷新");
        if(queue)return rebaseQueuePage(repo,steps,metadata.at("position").get<size_t>(),metadata.value("source",""),q);
    } else require(!queue,"外部 Git 操作已结束，请刷新");
    auto verify=[&] {
        if(rebasing)step.verify(repo,version);
        else if(picking)pick.verify(repo,version);
        else verifyHead(repo,version);
    };
    Handle<git_transaction,git_transaction_free> tx;
    IndexLock lock;
    if(apply) {
        require(q.value("confirmed",false),"请先确认合并操作");
        check(git_transaction_new(tx.out(),repo));
        auto branch=rebasing?step.branchRef:picking?pick.branchRef:"refs/heads/"+version.value("branch","");
        for(const char* ref:{"HEAD",branch.c_str(),rebasing?"REBASE_HEAD":picking?"CHERRY_PICK_HEAD":"MERGE_HEAD","ORIG_HEAD"})
            check(git_transaction_lock_ref(tx,ref),"其他工具正在修改分支或冲突状态");
        verify();
        lock.acquire(index,version);
        require(lock.copy.ptr!=nullptr,"找不到合并索引");
    }
    auto head=rebasing || picking?metadata.value("source",""):mergeHead(repo,version);
    require(q.at("mergeHead")==head,rebasing?"重放提交已变化，请刷新":picking?"拣选提交已变化，请刷新":"合并来源已变化，请刷新");
    if(op=="abortMergePreview" || op=="abortMerge") {
        require(q.at("originalMessage")==mergeMessage(repo),"合并说明已变化，请刷新后核对");
        MergeMetadata metadata(repo,head,apply);
        auto result=restoreHeadForAbort(repo,tip,index,lock,q,metadata.stamp);
        if(apply && !metadata.clear())result["warning"]="文件已还原，但合并状态清理不完整，请在原工具中核对。";
        return result;
    }
    if(op=="finishMerge")return finish(repo,tip,lock.copy,tx,version,q,head);
    auto name=q.at("path").get<std::string>();
    auto root=fs::u8path(git_repository_workdir(repo));
    auto path=checkedPath(root,name);
    const git_index_entry *base=nullptr,*ours=nullptr,*theirs=nullptr;
    check(git_index_conflict_get(&base,&ours,&theirs,index,name.c_str()),"该文件已没有冲突");
    require((ours && theirs) || (base && (ours || theirs)),"请在原工具中解决跨路径冲突");
    for(auto side:{base,ours,theirs})if(side) {
        require(name==side->path,"请在原工具中解决跨路径冲突");
        entry(&side->id,side->mode);
    }
    size_t remaining=limit;
    auto before=disk(path,remaining);
    Json item={{"path",name},{"ours",bool(ours)},{"theirs",bool(theirs)},{"external",true},{"digest",digest(before)}};
    if(rebasing)item["externalRebase"]=true;
    if(picking)item["externalPick"]=true;
    if(editable(before) && (!ours || !theirs || ours->mode==theirs->mode)) {
        auto& bytes=before.get_binary();
        item["content"]=std::string(bytes.begin(),bytes.end());
    }
    if(!apply) {
        if(op=="diff")return {{"text",item.value("content",before.is_null()?"工作区已删除该文件。请选择要保留的版本。":
            "无法预览此文件的文本。请选择要保留的完整版本。")}};
        return {{"item",std::move(item)}};
    }
    require(q.at("digest")==item.at("digest"),"冲突文件在编辑期间已变化，已保留最新内容");
    auto& answer=q.at("answer");
    auto choice=answer.value("choice","");
    Json after,target;
    auto side=choice=="theirs"?theirs:ours;
    if(choice=="edit") {
        auto text=answer.at("content").get<std::string>();
        require(item.contains("content") && text.size()<=1024*1024 && text.find('\0')==text.npos,
            "无法暂存编辑结果，请检查文件大小和编码");
        for(auto marker:{"<<<<<<<","|||||||","=======",">>>>>>>"})
            require(!text.starts_with(marker) && text.find(std::string("\n")+marker)==text.npos &&
                text.find(std::string("\r")+marker)==text.npos,"仍存在未移除的冲突标记");
        after=Json::binary(Bytes(text.begin(),text.end()));
    } else {
        require(choice=="ours" || choice=="theirs","请选择保留的版本");
        if(side)target=entry(&side->id,side->mode);
        remaining=limit;after=contents(repo,target,name.c_str(),remaining);
    }
    check(git_index_conflict_remove(lock.copy,name.c_str()),"无法更新冲突索引");
    replace(root,name,before,after);
    try {
        // Hold the checked worktree file against competing writers until publication.
        File current;
        bool present=current.open(path,GENERIC_READ);
        require(present==!after.is_null() && (!present || current.read(limit)==after.get_binary()),"文件内容已变化，已停止暂存");
        if(choice=="edit") {
            git_oid blob{};
            check(git_blob_create_from_workdir(&blob,repo,name.c_str()),"无法应用 Git 暂存规则");
            target=entry(&blob,(ours?ours:theirs)->mode);
        }
        if(!target.is_null())lock.set(repo,name,target,nullptr);
        verifyOthers(index,lock.copy,name,target);
        check(git_index_write(lock.copy),"无法准备冲突解决结果");
        lock.dirty=true;
        verify();
        if(!rebasing && !picking)require(mergeHead(repo,version)==head,"合并来源已变化");
        lock.publish();
    } catch(...) {
        try {replace(root,name,after,before);}
        catch(...) {throw std::runtime_error("未暂存，文件已被其他程序更改或无法回滚，请核对工作区");}
        throw;
    }
    return {{"path",name}};
}
}
