#include "history.hpp"
#include "git_handles.hpp"
#include "local.hpp"
#include <vector>

namespace mygh::gitdetail {
namespace {
// Use local tracking refs only: navigating the worktree never contacts a server.
bool protectedTip(git_repository* repo,const git_oid* id) {
    std::vector<git_oid> remotes;
    Handle<git_reference_iterator,git_reference_iterator_free> refs;
    check(git_reference_iterator_new(refs.out(),repo));
    while(true) {
        Ref ref;
        auto rc=git_reference_next(ref.out(),refs);
        if(rc==GIT_ITEROVER)break;
        check(rc);
        if(git_reference_is_remote(ref)) {
            if(auto target=git_reference_target(ref)) {
                if(git_oid_equal(id,target))return true;
                remotes.push_back(*target);
            }
        } else if(git_reference_is_tag(ref)) {
            auto target=git_reference_target(ref);
            if(target && git_oid_equal(id,target))return true;
            // Peel annotated tags, including nested tags, but skip lightweight tags.
            auto peeled=git_reference_target_peel(ref);
            if(peeled) {
                if(git_oid_equal(id,peeled))return true;
                continue;
            }
            Handle<git_object,git_object_free> obj;
            check(git_reference_peel(obj.out(),ref,GIT_OBJECT_ANY),"无法确认本地标签状态");
            if(git_oid_equal(id,git_object_id(obj)))return true;
        }
    }
    return !remotes.empty() && git_graph_reachable_from_any(repo,id,remotes.data(),remotes.size())!=0;
}
}
Json undoCandidate(git_repository* repo,git_commit* tip,git_index* index) {
    if(!tip || git_repository_head_detached(repo)!=0 || git_index_has_conflicts(index) ||
       git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)return nullptr;
    try {
        if(protectedTip(repo,git_commit_id(tip)))return nullptr;
        auto title=git_commit_summary(tip);
        return {{"sha",oid(git_commit_id(tip))},{"title",title?title:""},{"time",git_commit_time(tip)},
            {"parents",git_commit_parentcount(tip)}};
    } catch(const std::runtime_error&) {return nullptr;}
}
Json undoCommit(git_repository* repo,git_commit* tip,git_index* index,const Json& version,const Json& q) {
    if(!tip || !q.value("confirmed",false) || q.value("sha","")!=oid(git_commit_id(tip)))
        throw std::runtime_error("请确认要撤销的最新提交");
    auto ref="refs/heads/"+version.value("branch","");
    Handle<git_transaction,git_transaction_free> tx;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_lock_ref(tx,"HEAD"),"其他程序正在切换分支");
    check(git_transaction_lock_ref(tx,ref.c_str()),"当前分支正在被其他程序使用");
    auto state=local(git_repository_workdir(repo),{{"op","changes"}});
    if(!state.value("ok",false) || state.at("version")!=version || !state.at("undo").is_object())
        throw std::runtime_error("提交状态已变化、存在标签或已包含在远程跟踪分支中，无法撤销");
    // An existing staged version may be absent from disk. Preserve it verbatim.
    bool keepIndex=state.at("staged")!=0;
    Commit parent;
    Tree tree;
    if(git_commit_parentcount(tip)) {
        check(git_commit_parent(parent.out(),tip,0),"找不到父提交，请检查浅克隆边界");
        check(git_commit_tree(tree.out(),parent));
        check(git_transaction_set_target(tx,ref.c_str(),git_commit_id(parent),nullptr,"MyGitHub: undo last commit"));
    } else check(git_transaction_remove(tx,ref.c_str()));
    auto title=git_commit_summary(tip),body=git_commit_body(tip);
    Json result={{"title",title?title:""},{"body",body?body:""},{"keptIndex",keepIndex},{"previous",oid(git_commit_id(tip))}};
    Ref backup;
    check(git_reference_create(backup.out(),repo,"ORIG_HEAD",git_commit_id(tip),1,"MyGitHub: before undo"),
        "无法保存撤销前的提交位置");
    check(git_transaction_commit(tx),"无法移动本地分支，请刷新后检查仓库");
    if(!keepIndex) {
        // Undo never performs a checkout. A failed index update leaves the old
        // snapshot staged, so the worktree and staged file data remain intact.
        auto rc=git_index_read(index,1);
        if(rc<0 || oid(git_index_checksum(index))!=version.value("index","") ||
           (tree.ptr?git_index_read_tree(index,tree):git_index_clear(index))<0 || git_index_write(index)<0)
            result["warning"]="已撤销提交，但暂存区没有重置，请核对文件后再提交";
    }
    return result;
}
}
