#include "discard.hpp"
#include "large_files.hpp"
#include "worktree_win.hpp"
#include <wincrypt.h>
#include <map>

namespace mygh::gitdetail {
using namespace worktree;
namespace {
// The saved payload contains the unfiltered worktree bytes and any staged
// blob that is not already protected by HEAD. Nothing is added to Git refs.
struct Protected {
    DATA_BLOB output{};
    ~Protected(){if(output.pbData){SecureZeroMemory(output.pbData,output.cbData);LocalFree(output.pbData);}}
    Bytes convert(Bytes& bytes,bool save) {
        DATA_BLOB input{DWORD(bytes.size()),bytes.data()};
        auto ok=save?CryptProtectData(&input,L"MyGitHub discard",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output):
            CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output);
        require(ok!=FALSE,"无法使用当前 Windows 用户保护或读取恢复记录");
        return {output.pbData,output.pbData+output.cbData};
    }
};
fs::path latest(const fs::path& dir) {
    fs::path newest;
    if(fs::exists(dir))for(auto& f:fs::directory_iterator(dir))
        if(f.path().extension()==L".dpapi" && f.path()>newest)newest=f.path();
    require(!newest.empty(),"此账号在当前仓库、分支和提交上没有可恢复的记录");
    return newest;
}
Json load(const fs::path& path) {
    File f;require(f.open(path,GENERIC_READ),"恢复记录已移除");
    auto encrypted=f.read(limit+16*1024*1024);
    auto plain=Protected{}.convert(encrypted,false);
    return Json::from_cbor(plain);
}
fs::path save(const fs::path& dir,Bytes& payload) {
    auto encrypted=Protected{}.convert(payload,true);
    fs::create_directories(dir);
    FILETIME stamp{};GetSystemTimeAsFileTime(&stamp);
    auto path=dir/(std::to_wstring((uint64_t(stamp.dwHighDateTime)<<32)|stamp.dwLowDateTime)+L".dpapi");
    auto temp=path;temp+=L".tmp";
    {
        File f;f.open(temp,GENERIC_WRITE,CREATE_NEW);
        f.write(encrypted);
    }
    require(MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)!=FALSE,"无法保存恢复记录，未丢弃文件");
    require(Json::to_cbor(load(path))==payload,"无法核对恢复记录，未丢弃文件");
    return path;
}

std::pair<Json,fs::path> recoveryScope(git_repository* repo,const fs::path& root,const Json& q) {
    auto& version=q.at("version");
    auto scope=Json{{"repo",utf(fs::canonical(fs::u8path(git_repository_path(repo))))},{"work",utf(fs::canonical(root))},
        {"owner",q.at("owner")},{"head",version.at("head")},{"branch",version.at("branch")}};
    auto dir=fs::u8path(q.at("recovery").get<std::string>())/blobId(scope.dump());
    require(dir.is_absolute(),"无法定位本机恢复目录");
    return {std::move(scope),std::move(dir)};
}
// Never write a temporary Git blob during review. Reconstruct the entire
// working version first. Only allow a reversible checkout EOL conversion.
Json lineTarget(git_repository* repo,git_index* index,const std::string& name,const Json& work,const Json& q) {
    auto edit=reviewLines(repo,index,name,q);
    require(edit.missing==work.is_null(),"文件已发生变化，请刷新后重试");
    auto binary=[](const std::string& s){return Json::binary(Bytes(s.begin(),s.end()));};
    auto matches=[&](const std::string& s){
        if(work.is_null())return s.empty();
        const auto& raw=work.get_binary();
        return raw.size()==s.size() && (s.empty() || memcmp(s.data(),raw.data(),s.size())==0);
    };
    if(!matches(edit.before) || edit.before.find('\n')==std::string::npos) {
        Handle<git_filter_list,git_filter_list_free> filters;
        check(git_filter_list_load(filters.out(),repo,nullptr,name.c_str(),GIT_FILTER_TO_WORKTREE,GIT_FILTER_DEFAULT),
            "无法核对换行规则");
        if(filters.ptr) {
            auto convert=[&](std::string& text) {
                struct Buffer {git_buf data=GIT_BUF_INIT;~Buffer(){git_buf_dispose(&data);}} buf;
                check(git_filter_list_apply_to_buffer(&buf.data,filters,text.data(),text.size()),"无法核对检出内容");
                std::string result(buf.data.ptr?buf.data.ptr:"",buf.data.size);
                if(result==text)return;
                std::string crlf;
                for(auto c:text){if(c=='\n')crlf+='\r';crlf+=c;}
                require(result==crlf,"检出规则会改变其他内容，已停止按行丢弃");
                text=std::move(result);
            };
            convert(edit.before);convert(edit.after);
        }
    }
    require(matches(edit.before),"文件内容或换行已变化，请刷新后重新选择");
    return edit.removed?Json(nullptr):binary(edit.after);
}
void publishFiles(const fs::path& root,const Json& files,const std::vector<Json>& clean,
                  bool restore,const fs::path& record,IndexLock& lock) {
    size_t done=0;
    auto change=[&](size_t i,bool reverse) {
        auto& item=files.at(i);
        const auto& work=item.at("work");
        replace(root,item.value("path",""),reverse?clean[i]:work,reverse?work:clean[i]);
    };
    try {
        for(;done<files.size();++done)change(done,restore);
        lock.publish();
    } catch(...) {
        bool failed=false;
        // A failed write can also fail while undoing its own partial output.
        // Never retire the verified backup unless all original bytes are back.
        if(done<files.size())try {
            auto& current=files.at(done);
            size_t budget=limit;
            failed=disk(checkedPath(root,current.value("path","")),budget)!=(restore?clean[done]:current.at("work"));
        } catch(...){failed=true;}
        while(done)try {change(--done,!restore);}catch(...){failed=true;}
        if(failed)throw std::runtime_error("部分文件无法回滚，已保留恢复记录，请检查工作区");
        if(!restore)DeleteFileW(record.c_str());
        throw;
    }
}

}

Json changeFiles(git_repository* repo,git_index* index,git_tree* base,git_status_list* list,
                 const std::string& folder,const Json& q) {
    bool restore=q.value("restore",false),apply=q.at("op")=="changeFiles";
    bool partial=q.contains("lines");
    if(partial)require(!restore && !q.value("all",false) && !q.value("staged",false) &&
        !q.value("ignoreWhitespace",false) && q.at("paths").is_array() && q.at("paths").size()==1 &&
        q.at("lines").is_array() && !q.at("lines").empty(),"按行丢弃仅适用于单个未过滤的工作区文件");
    auto version=q.at("version");
    auto root=fs::u8path(git_repository_workdir(repo));
    require(fs::equivalent(root,fs::u8path(folder)),"请打开工作区根目录");
    auto [scope,dir]=recoveryScope(repo,root,q);
    Handle<git_transaction,git_transaction_free> tx;
    IndexLock lock;
    if(apply) {
        require(q.value("confirmed",false),"请先核对选中的文件");
        check(git_transaction_new(tx.out(),repo));
        check(git_transaction_lock_ref(tx,"HEAD"),"其他程序正在切换分支");
        auto ref="refs/heads/"+version.value("branch","");
        check(git_transaction_lock_ref(tx,ref.c_str()),"其他程序正在修改当前分支");
        verifyHead(repo,version);
        lock.acquire(index,version);
    }
    fs::path record;
    Json snapshot={{"scope",scope},{"files",Json::array()}};
    if(partial)snapshot["lines"]=q.at("lines");
    auto paths=Json::array(),summary=Json::array();
    size_t remaining=limit,checkoutBudget=limit;
    std::vector<Json> clean;
    if(restore) {
        record=latest(dir);snapshot=load(record);
        require(snapshot.at("scope")==scope,"恢复记录不属于当前账号或工作区");
        for(const auto& item:snapshot.at("files")) {
            auto name=item.value("path","");
            auto work=disk(checkedPath(root,name),checkoutBudget);
            // After an interrupted batch some paths may already match their
            // original version. They need no write, but must not block others.
            auto staged=indexed(index,name);
            require((digest(work)==item.value("cleanWork","") || work==item.at("work")) &&
                (staged==item.at("cleanIndex") || staged==item.at("index")),
                "同名文件或暂存内容已有新变更，请先保留这些变更再恢复");
            clean.push_back(std::move(work));
        }
    } else {
        std::set<std::string> candidates,seen;
        for(size_t i=0;i<git_status_list_entrycount(list);++i) {
            auto item=git_status_byindex(list,i);
            if(item->head_to_index)candidates.insert(item->head_to_index->new_file.path);
            if(item->index_to_workdir && !hydratedMatch(repo,item->index_to_workdir))
                candidates.insert(item->index_to_workdir->new_file.path);
        }
        for(const auto& path:q.at("paths")) {
            auto name=path.get<std::string>();
            require(candidates.contains(name) && seen.insert(name).second,"文件列表已变化，请重新选择");
            require(!lfsFilter(repo,name.c_str(),false) && !lfsFilter(repo,name.c_str(),true),
                    "请使用 Git LFS 工具还原受管理的文件，以免用指针覆盖原件");
            auto work=disk(checkedPath(root,name),remaining);
            auto stage=indexed(index,name),head=partial?stage:committed(base,name);
            auto stagedBytes=stage==head?Json(nullptr):contents(repo,stage,nullptr,remaining);
            auto replacement=partial?lineTarget(repo,index,name,work,q):contents(repo,head,name.c_str(),checkoutBudget);
            require(stage!=head || work!=replacement,"文件已还原或仅有属性变更，请刷新后重试");
            snapshot.at("files").push_back({{"path",name},{"work",std::move(work)},{"index",stage},
                {"stagedBytes",std::move(stagedBytes)},{"cleanWork",digest(replacement)},{"cleanIndex",head}});
            clean.push_back(std::move(replacement));
        }
        if(q.value("all",false))require(seen==candidates,"工作区的文件列表已变化，请刷新后重试");
    }
    auto& files=snapshot.at("files");
    require(!files.empty(),"没有选中可操作的文件");
    for(const auto& item:files) {
        auto name=item.value("path","");
        paths.push_back(name);
        bool staged=item.at("index")!=item.at("cleanIndex");
        const auto& baseline=clean.at(summary.size());
        const auto& work=item.at("work");
        auto action=baseline==work?"保留":(restore?work:baseline).is_null()?"移除":
            (restore?baseline:work).is_null()?"重建":"还原";
        summary.push_back({{"path",name},{"action",action},{"staged",staged}});
        if(apply && staged && (!restore || indexed(index,name)!=item.at("index")))
            lock.set(repo,name,item.at(restore?"index":"cleanIndex"),restore?item.at("stagedBytes"):Json(nullptr));
    }
    auto encoded=Json::to_cbor(snapshot);
    auto token=fingerprint(encoded);
    auto count=snapshot.contains("lines")?snapshot.at("lines").size():0;
    if(!apply)return {{"files",summary},{"review",token},{"lineCount",count}};
    require(q.value("review","")==token,"文件在确认期间发生变化，请刷新后重新核对");
    lock.prepare(index,files,restore);
    if(!restore)record=save(dir,encoded);
    publishFiles(root,files,clean,restore,record,lock);
    Json result={{"paths",paths},{"restore",restore},{"lineCount",count}};
    if(lock.dirty)result["index"]=oid(git_index_checksum(lock.copy));
    if(restore && !DeleteFileW(record.c_str()))result["warning"]="文件已恢复，无法移除本机记录";
    return result;
}

// Abort only reconciles index changes and unmerged paths with the original
// tree. Unstaged-only and untracked files are never candidates. Keep Git's
// unmerged stages out of recovery: restoring a file must not restart a merge.
Json worktree::restoreHeadForAbort(git_repository* repo,git_commit* tip,git_index* index,
                                   IndexLock& lock,const Json& q,const std::string& stamp) {
    bool apply=q.at("op")=="abortMerge";
    auto root=fs::u8path(git_repository_workdir(repo));
    auto [scope,dir]=recoveryScope(repo,root,q);
    Tree base;
    check(git_commit_tree(base.out(),tip));
    Handle<git_diff,git_diff_free> diff;
    check(git_diff_tree_to_index(diff.out(),repo,base,index,nullptr),"无法核对合并文件");
    std::map<std::string,bool> paths;
    for(size_t i=0;i<git_diff_num_deltas(diff);++i) {
        auto delta=git_diff_get_delta(diff,i);
        require(delta->new_file.path && delta->old_file.path &&
            std::string_view(delta->old_file.path)==delta->new_file.path,"请在原工具中处理跨路径更改");
        paths[delta->new_file.path]=false;
    }
    for(size_t i=0;i<git_index_entrycount(index);++i) {
        auto e=git_index_get_byindex(index,i);
        if(!GIT_INDEX_ENTRY_STAGE(e))continue;
        entry(&e->id,e->mode);
        paths[e->path]=true;
    }
    require(paths.size()<=10000,"合并涉及的文件过多，请在原工具中处理");
    Json snapshot={{"scope",scope},{"files",Json::array()},{"merge",stamp},{"version",q.at("version")}};
    auto& files=snapshot.at("files");
    Json summary=Json::array();
    std::vector<Json> clean;
    size_t remaining=limit,checkoutBudget=limit;
    for(const auto& [name,conflict]:paths) {
        auto path=checkedPath(root,name);
        auto head=committed(base,name);
        auto stage=conflict?head:indexed(index,name);
        auto work=disk(path,remaining);
        if(!conflict) {
            // A new edit on top of a staged result or a recreated deletion
            // must not be lost, even if the old index checksum still matches.
            git_oid id{};
            if(stage.is_null()!=work.is_null() || (!stage.is_null() &&
                (git_repository_hashfile(&id,repo,name.c_str(),GIT_OBJECT_BLOB,name.c_str())<0 ||
                 oid(&id)!=stage.value("id",""))))
                throw std::runtime_error("暂存后文件又有修改，请先保留新内容再中止合并："+name);
        }
        auto stagedBytes=stage==head?Json(nullptr):contents(repo,stage,nullptr,remaining);
        auto target=contents(repo,head,name.c_str(),checkoutBudget);
        auto action=target==work?"仅重置索引":target.is_null()?"移除":work.is_null()?"重建":"还原";
        summary.push_back({{"path",name},{"action",action},{"conflict",conflict}});
        files.push_back({{"path",name},{"index",stage},{"work",std::move(work)},{"conflict",conflict},
            {"stagedBytes",std::move(stagedBytes)},{"cleanIndex",head},{"cleanWork",digest(target)}});
        clean.push_back(std::move(target));
    }
    auto encoded=Json::to_cbor(snapshot);
    auto review=fingerprint(encoded);
    if(!apply)return {{"review",review},{"files",std::move(summary)}};
    require(q.value("review","")==review,"合并文件在确认期间发生变化，请重新核对");
    for(const auto& item:files) {
        auto name=item.value("path","");
        auto& target=item.at("cleanIndex");
        if(item.at("conflict")==true) {
            check(git_index_conflict_remove(lock.copy,name.c_str()),"无法重置冲突索引");
            lock.dirty=true;
            if(target.is_null())continue;
        }
        lock.set(repo,name,target,nullptr);
    }
    require(!git_index_has_conflicts(lock.copy),"仍有未处理的冲突，请重新核对");
    lock.prepare(index,files,false);
    git_oid tree{};
    check(git_index_write_tree_to(&tree,lock.copy,repo),"无法核对还原后的暂存区");
    require(git_oid_equal(&tree,git_commit_tree_id(tip)),"暂存区与合并前不一致，已停止中止操作");
    verifyHead(repo,q.at("version"));
    if(!files.empty()) {
        auto record=save(dir,encoded);
        publishFiles(root,files,clean,false,record,lock);
    }
    return {{"count",files.size()}};
}
}
