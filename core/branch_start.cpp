#include "branch_start.hpp"
#include "checkout_conflicts.hpp"
#include "fork.hpp"
#include "git_handles.hpp"
#include "stash.hpp"
#include "large_files.hpp"

namespace mygh {
namespace {
using namespace gitdetail;
using Transaction=Handle<git_transaction,git_transaction_free>;

std::string newName(const Json& q) {
    auto name=q.at("target").get<std::string>();
    if(!q.value("confirmed",false) || !validBranchName(name) || name=="@" || name.starts_with("refs/"))
        throw std::runtime_error("请核对新的本地分支名称");
    return name;
}
void lock(git_transaction* tx,const std::string& ref) {
    check(git_transaction_lock_ref(tx,ref.c_str()),"分支名称冲突或引用正在使用，请刷新后再试");
}
void vacant(git_repository* repo,const std::string& target) {
    Ref existing;
    if(git_reference_lookup(existing.out(),repo,target.c_str())!=GIT_ENOTFOUND)
        throw std::runtime_error("已有同名分支或无法读取引用，未覆盖");
}
void verify(git_repository* repo,const std::string& folder,const Json& version,const std::string& name,
            const Json& base,bool stashed=false) {
    auto current=local(folder,{{"op","changes"}});
    if(!current.value("ok",false) || current.at("version").at("head")!=version.at("head") ||
       current.at("version").at("branch")!=version.at("branch") ||
       (stashed?!current.at("rows").empty():current.at("version")!=version) ||
       git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)
        throw std::runtime_error("仓库状态已变化，请重新核对工作区与搁置记录");
    if(!base.is_null() && base.value("kind","")!="local" &&
       current.at("origin").value("repo","")!=base.at("repo").get_ref<const std::string&>())
        throw std::runtime_error("origin 已变化，请重新选择起点");
    for(const auto& item:current.at("branches")) {
        const auto& other=item.get_ref<const std::string&>();
        if(other==name || other.starts_with(name+"/") || name.starts_with(other+"/"))
            throw std::runtime_error("分支名称与已有本地分支冲突");
    }
}
std::string sourceRef(const Json& base) {
    auto kind=base.value("kind",""),name=base.value("name","");
    if(!validBranchName(name))throw std::runtime_error("起点分支名无效");
    if(kind=="local")return "refs/heads/"+name;
    if(kind=="origin")return "refs/remotes/origin/"+name;
    if(kind=="parent" && base.at("parent").value("branch","")==name)
        return parentBaseRef(base.value("repo",""),base.at("parent"));
    throw std::runtime_error("请选择有效的分支起点");
}
}

Json nameFirstBranch(git_repository* repo,const std::string& folder,const Json& version,const Json& q) {
    auto name=newName(q),target="refs/heads/"+name;
    auto branch=version.value("branch","");
    if(!q.value("firstBranch",false) || name==branch || !version.value("head","").empty() || !validBranchName(branch))
        throw std::runtime_error("请确认首次提交的分支名");
    Transaction tx;
    check(git_transaction_new(tx.out(),repo));
    lock(tx,"HEAD");lock(tx,"refs/heads/"+branch);lock(tx,target);
    vacant(repo,target);
    verify(repo,folder,version,name,nullptr);
    check(git_transaction_set_symbolic_target(tx,"HEAD",target.c_str(),nullptr,nullptr));
    check(git_transaction_commit(tx),"未能更新首次提交的分支名，请刷新");
    return {{"renamed",name},{"firstBranch",true}};
}

Json branchFromBase(git_repository* repo,const std::string& folder,git_commit* head,const Json& version,
                    const Json& q,size_t changes,const CheckoutProgress* progress) {
    if(!head || version.value("detached",false) || q.value("op","")!="checkout" || q.contains("startPoint") ||
       q.contains("remoteTip") || q.contains("pullTip") || q.contains("expectedTip"))
        throw std::runtime_error("请在本地分支上选择一个新分支起点");
    const auto& base=q.at("branchBase");
    auto source=sourceRef(base),name=newName(q),target="refs/heads/"+name;
    auto branch=version.value("branch",""),current="refs/heads/"+branch;
    if(!validBranchName(branch) || target==current || target==source)
        throw std::runtime_error("请使用新的本地分支名");
    Transaction tx,creation;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_new(creation.out(),repo));
    lock(tx,"HEAD");lock(tx,current);
    if(source!=current)lock(tx,source);
    lock(creation,target);
    vacant(repo,target);
    verify(repo,folder,version,name,base);
    Ref ref;
    check(git_reference_lookup(ref.out(),repo,source.c_str()),"起点已移除，请刷新");
    auto id=git_reference_target(ref);
    if(!id || oid(id)!=base.value("tip",""))throw std::runtime_error("起点已更新，请重新选择");
    Commit dest;
    check(git_commit_lookup(dest.out(),repo,id),"起点提交不可用，请先抓取");
    bool move=!git_oid_equal(id,git_commit_id(head));
    auto strategy=q.value("strategy","");
    if(move && changes && strategy!="bring" && strategy!="leave")
        return {{"chooseStrategy",true},{"count",changes},{"target",name}};
    auto message="checkout: moving from "+branch+" to "+name;
    check(git_transaction_set_target(creation,target.c_str(),id,nullptr,"branch: Created from selected base"));
    check(git_transaction_set_symbolic_target(tx,"HEAD",target.c_str(),nullptr,message.c_str()));
    bool leave=move && changes && strategy=="leave";
    if(q.contains("stashRetry") && !leave)throw std::runtime_error("检出目标或更改已变化，请重新选择");
    if(leave) {
        CheckoutConflicts::verifyRetry(repo,dest,q);
        reportCheckout(progress,CheckoutPhase::Stashing);
        stashAll(repo,branch);
        verify(repo,folder,version,name,base,true);
    }
    git_checkout_options opts=GIT_CHECKOUT_OPTIONS_INIT;
    opts.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED;
    LfsSwitch lfs(q,progress);
    CheckoutConflicts conflicts;
    conflicts.observe(opts);
    if(move) {
        int rc=lfs.checkout(repo,dest,opts);
        if(rc<0)return conflicts.failure(repo,dest,q,rc,leave);
    }
    // Publish the branch before pointing HEAD at it. Do not delete a branch
    // after releasing its lock, as a different worktree may already be using it.
    reportCheckout(progress,CheckoutPhase::UpdatingHead);
    bool created=git_transaction_commit(creation)==0;
    if(!created || git_transaction_commit(tx)<0) {
        if(move && lfs.restore(repo,head,current,dest,opts)<0)
            throw std::runtime_error("切换与文件恢复未完成，请核对分支、暂存区和工作区");
        if(created)throw std::runtime_error("已创建分支，但未能切换 HEAD。请刷新核对分支和搁置记录");
        throw std::runtime_error("切换未完成，请刷新核对新分支和搁置记录");
    }
    Json result={{"created",name},{"stashed",leave}};
    if(move)lfs.complete(repo,result);
    return result;
}
}
