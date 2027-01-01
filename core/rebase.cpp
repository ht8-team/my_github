#include "merge.hpp"
#include "rebase_queue.hpp"
#include "history.hpp"
#include "local.hpp"
#include <vector>

namespace mygh::gitdetail {
namespace {
// Walk the entire current-only side, independent of the paginated UI. A merge
// would need an explicit flatten/preserve decision. Never discard a parent.
std::vector<git_oid> commitsUntil(git_repository* repo,git_commit* tip,const git_oid* stop) {
    std::vector<git_oid> ids;
    auto id=*git_commit_id(tip);
    while(!git_oid_equal(&id,stop)) {
        Commit item;
        check(git_commit_lookup(item.out(),repo,&id),"无法读取变基范围");
        checkRewriteCommit(item);
        auto parent=git_commit_parent_id(item,0);
        if(!parent)throw std::runtime_error("变基范围不在当前分支的直线历史中");
        ids.push_back(id);
        id=*parent;
    }
    if(!ids.empty())checkRewriteRange(repo,ids);
    return ids;
}
void lockRecovery(git_transaction* tx) {
    check(git_transaction_lock_ref(tx,"ORIG_HEAD"),"无法锁定 ORIG_HEAD，请稍后重试");
}
Json undoRebase(git_repository* repo,git_commit* tip,const Json& version,const Json& q,const std::string& ref) {
    auto base=q.value("base","");
    git_oid previous{},onto{};
    if(base.size()!=GIT_OID_HEXSZ || git_oid_fromstr(&onto,base.c_str())<0 ||
       git_reference_name_to_id(&previous,repo,"ORIG_HEAD")<0 || oid(&previous)!=q.value("previous","") ||
       q.value("commit","")!=oid(git_commit_id(tip)))throw std::runtime_error("变基恢复记录已变化");
    auto chain=commitsUntil(repo,tip,&onto);
    Json result={{"commit",oid(&previous)}};
    installWorktree(result,repo,q,ref,&previous,"MyGitHub: undo rebase",nullptr,[&](git_transaction* tx) {
        lockRecovery(tx);
        git_oid saved{};
        Handle<git_reflog,git_reflog_free> log;
        check(git_reflog_read(log.out(),repo,ref.c_str()),"无法读取变基记录");
        auto entry=git_reflog_entry_byindex(log,0);
        if(!entry || !git_reflog_entry_message(entry) || git_reflog_entry_message(entry)!="MyGitHub: rebase onto "+base ||
           !git_oid_equal(git_reflog_entry_id_new(entry),git_commit_id(tip)) ||
           !git_oid_equal(git_reflog_entry_id_old(entry),&previous) ||
           git_reference_name_to_id(&saved,repo,"ORIG_HEAD")<0 || !git_oid_equal(&saved,&previous))
            throw std::runtime_error("分支操作记录或 ORIG_HEAD 已变化，无法撤销变基");
        if(!chain.empty())checkRewriteRange(repo,chain);
    });
    return result;
}
}

Json branchRebase(git_repository* repo,git_commit* tip,const Json& version,const Json& q) {
    const bool queue=q.at("op")=="rebaseQueue";
    const bool apply=!queue && q.at("op")!="rebasePreview";
    if(apply && !q.value("confirmed",false))throw std::runtime_error("请先确认变基操作");
    if(!tip || git_repository_is_shallow(repo)!=0)throw std::runtime_error("变基需要完整的本地分支历史");
    auto branch=version.value("branch",""),ref="refs/heads/"+branch;
    if(q.at("op")=="undoRebase")return undoRebase(repo,tip,version,q,ref);
    auto name=q.value("target","");
    bool remote=q.value("remote",false);
    if(!validBranchName(name) || (remote?(!name.starts_with("origin/") || name=="origin/HEAD"):name==branch))
        throw std::runtime_error("请选择其他本地分支或 origin 跟踪分支作为基底");
    Ref target;
    check(git_branch_lookup(target.out(),repo,name.c_str(),remote?GIT_BRANCH_REMOTE:GIT_BRANCH_LOCAL),"找不到变基目标分支");
    auto onto=git_reference_target(target),head=git_commit_id(tip);
    if(!onto || ((apply || queue || q.contains("targetHead")) && q.value("targetHead","")!=oid(onto)))
        throw std::runtime_error("变基目标已更新，请重新预览");
    git_oid fork{};
    check(git_merge_base(&fork,repo,head,onto),"两个分支没有共同历史，无法变基");
    if(git_oid_equal(&fork,onto)) {
        if(queue)throw std::runtime_error("无需变基，请重新预览");
        return {{"mode","current"},{"source",name},{"head",oid(head)},{"branch",branch}};
    }
    auto chain=commitsUntil(repo,tip,&fork);
    if(queue) {
        std::vector<RebaseInstruction> steps;
        steps.reserve(chain.size());
        for(auto it=chain.rbegin();it!=chain.rend();++it)steps.push_back({"pick",oid(&*it)});
        return rebaseQueuePage(repo,steps,q.at("position").get<size_t>(),q.value("conflictSha",""),q);
    }
    git_oid updated=*onto;
    Json result;
    if(chain.empty()) {
        size_t ahead=0,behind=0;
        check(git_graph_ahead_behind(&ahead,&behind,repo,head,onto));
        Json review={{"action","fastForward"},{"version",version},{"target",name},{"remote",remote},{"targetHead",oid(onto)}};
        if(!apply)return {{"mode","fastForward"},{"targetHead",oid(onto)},{"commits",behind},{"review",review}};
        if(q.at("review")!=review)throw std::runtime_error("快进预览已变化，请重新确认");
    } else {
        // Only the repository determines the plan. Ignore caller-supplied
        // selection, switch and create-branch fields from other operations.
        Json plan={{"op",q.at("op")},{"target",name},{"remote",remote},{"version",version},{"picks",Json::array()}};
        for(auto it=chain.rbegin();it!=chain.rend();++it)plan["picks"].push_back(oid(&*it));
        for(auto field:{"resolutions","author","email","review"})if(q.contains(field))plan[field]=q.at(field);
        if(!apply && !isolateMergeWrites(repo))throw std::runtime_error("无法在内存中预览变基");
        result=replaySeries(repo,plan,onto,updated);
        if(!apply) {
            result["mode"]="rebase";result["commits"]=chain.size();result["total"]=chain.size();
            return result;
        }
    }
    auto log="MyGitHub: rebase onto "+oid(onto);
    Json applied={{"commit",oid(&updated)},{"previous",oid(head)},{"base",oid(onto)},{"source",name},
                  {"count",chain.size()},{"rebase",true}};
    installWorktree(applied,repo,q,ref,&updated,log.c_str(),target,[&](git_transaction* tx) {
        lockRecovery(tx);
        if(!chain.empty())checkRewriteRange(repo,chain);
        check(git_transaction_set_target(tx,"ORIG_HEAD",head,nullptr,"MyGitHub: before rebase"));
    });
    return applied;
}
}
