#include "pull_preview.hpp"
#include "git_handles.hpp"
#include "git_http.hpp"
#include "local.hpp"
#include <git2/sys/mempack.h>
#include <git2/sys/odb_backend.h>

namespace mygh::gitdetail {
namespace {
std::string mergeability(git_repository* repo,git_commit* base,git_commit* head) {
    // Even a dry-run merge can synthesize blobs. Only this request owns the
    // repository handle. Discard all temporary objects with its memory backend.
    Handle<git_odb,git_odb_free> odb;
    git_odb_backend* memory=nullptr;
    if(git_repository_odb(odb.out(),repo)<0 || git_mempack_new(&memory)<0)return "unknown";
    if(git_odb_add_backend(odb,memory,999)<0){memory->free(memory);return "unknown";}
    Handle<git_index,git_index_free> result;
    git_merge_options options=GIT_MERGE_OPTIONS_INIT;
    options.flags|=GIT_MERGE_FAIL_ON_CONFLICT;
    int rc=git_merge_commits(result.out(),repo,base,head,&options);
    if(rc==GIT_EMERGECONFLICT)return "conflict";
    if(rc<0)return "unknown";
    return git_index_has_conflicts(result)?"conflict":"clean";
}
}
Json pullRange(git_repository* repo,git_commit* head,const Json& version,const Json& q) {
    auto branch=version.value("branch",""),base=q.value("base","");
    if(!head || git_repository_head_detached(repo)!=0 || version.at("head")!=q.at("version").at("head") ||
       version.at("branch")!=q.at("version").at("branch"))
        throw std::runtime_error("当前分支或提交已改变，请刷新工作区");
    if(!validBranchName(base) || base==branch)throw std::runtime_error("请选择不同的目标分支");
    auto origin=originState(repo,branch,version.value("head",""));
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
        {"behind",behind},{"synced",synced},{"branch",branch},{"sha",oid(current)}};
    if(q.value("verifyOnly",false)) {
        if(!q.contains("baseTip") || !synced || !ahead)throw std::runtime_error("请先同步当前分支，再重新预览");
        result["url"]="https://github.com/"+name+"/compare/"+encode(base)+"..."+encode(branch)+"?expand=1";
    } else if(q.value("summary",true)) {
        Commit destination;
        check(git_commit_lookup(destination.out(),repo,id));
        result["merge"]=!ahead?"empty":!behind?"clean":mergeability(repo,destination,head);
    }
    return result;
}
}
