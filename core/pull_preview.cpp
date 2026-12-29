#include "pull_preview.hpp"
#include "git_handles.hpp"
#include "git_http.hpp"
#include "local.hpp"
#include "merge.hpp"

namespace mygh::gitdetail {
Json pullRange(git_repository* repo,git_commit* head,const Json& version,const Json& q) {
    auto branch=version.value("branch",""),base=q.value("base","");
    if(!head || git_repository_head_detached(repo)!=0 || version.at("head")!=q.at("version").at("head") ||
       version.at("branch")!=q.at("version").at("branch"))
        throw std::runtime_error("当前分支或提交已改变，请刷新工作区");
    auto origin=originState(repo,branch,version.value("head",""));
    auto source=origin.value("branch",branch);
    if(origin.value("syncBlocked",false) || source!=q.value("originBranch",branch))
        throw std::runtime_error("跟踪分支已变化或不受支持，请重新核对");
    const bool syncing=q.value("op","")=="syncPreview";
    if(syncing) {
        if(source.empty() || !q.contains("originBranch") || !q.at("incoming").is_boolean() ||
           q.value("verifyOnly",false) || (!q.value("summary",true) && !q.contains("baseTip")))
            throw std::runtime_error("请重新核对同步方向和跟踪分支");
        base=source;
    } else if(!validBranchName(base) || base==source)throw std::runtime_error("请选择不同的目标分支");
    auto name=origin.value("repo","");
    if(name.empty() || q.value("repo","")!=name)throw std::runtime_error("origin 已改变，请刷新工作区");
    Ref target;
    check(git_reference_lookup(target.out(),repo,("refs/remotes/origin/"+base).c_str()),"未找到目标分支，请先抓取 origin");
    auto id=git_reference_target(target);
    if(!id)throw std::runtime_error("请选择 origin 的实际分支");
    auto baseTip=oid(id);
    if(q.contains("baseTip") && q.at("baseTip")!=baseTip)
        throw std::runtime_error("目标分支有新提交，请重新预览");
    bool synced=origin.value("ahead",-1)==0 && origin.value("behind",-1)==0;
    auto current=git_commit_id(head);
    git_oid common{};
    check(git_merge_base(&common,repo,current,id),"两个分支没有可用的共同提交，请核对历史或抓取 origin");
    size_t ahead=0,behind=0;
    check(git_graph_ahead_behind(&ahead,&behind,repo,current,id));
    Json result={{"base",base},{"baseTip",baseTip},{"common",oid(&common)},{"commits",ahead},
        {"behind",behind},{"synced",synced},{"branch",source},{"sha",oid(current)}};
    if(syncing) {
        // Each direction shows only the changes introduced since the
        // common ancestor, never a reversal of the opposite side's work.
        bool incoming=q.at("incoming").get<bool>();
        result["sha"]=incoming?baseTip:oid(current);
        result["commits"]=incoming?behind:ahead;
        result["ahead"]=ahead;
        result["incoming"]=incoming;
        if(q.value("summary",true))
            result["merge"]=ahead && behind?"diverged":(incoming?behind:ahead)?"clean":"empty";
        return result;
    }
    if(q.value("verifyOnly",false)) {
        if(!q.contains("baseTip") || !synced || !ahead)throw std::runtime_error("请先同步当前分支，再重新预览");
        result["url"]="https://github.com/"+name+"/compare/"+encode(base)+"..."+encode(source)+"?expand=1";
    } else if(q.value("summary",true)) {
        Commit destination;
        check(git_commit_lookup(destination.out(),repo,id));
        result["merge"]=!ahead?"empty":!behind?"clean":mergeability(repo,destination,head);
    }
    return result;
}
}
