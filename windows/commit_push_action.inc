// Desktop owns this job only from final confirmation until the local commit
// completes. The ordinary progress dialog then owns the transfer lifetime.
std::unique_ptr<GitJob> pendingCommitPush;
bool pushPreference() const {
    return selected>=0 && !accounts.at(selected).contains("sshRepo") &&
        repoLibrary.pushAfterCommit(path,origin.value("repo",""),checkout);
}
bool canConfigurePush() const {
    if(!localMode || localLog || localView.stash || localView.detached || localView.merging() ||
       !localView.amendSha.empty() || selected<0 || accounts.at(selected).contains("sshRepo") ||
       !checkout.is_object() || checkout.value("path","")!=path ||
       !repoLibrary.origins.contains(path) || repoLibrary.origins.at(path)!=origin.value("repo",""))return false;
    return pushPreference() || !syncBranch().empty();
}
bool pushEnabled() const {
    if(!canConfigurePush() || !pushPreference() || fetching.job || origin.value("behind",0)>0)return false;
    auto target=syncBranch();
    if(target.empty())return false;
    if(trackingTips.contains("origin/"+target))return origin.contains("ahead") && origin.contains("behind");
    return target==version.value("branch","");
}
std::unique_ptr<GitJob> commitPushJob() const {
    if(!pushEnabled())return {};
    auto job=std::make_unique<GitJob>();
    job->account=accounts.at(selected);
    job->title=L"提交后推送";
    job->path=path;
    auto target=syncBranch();
    auto tip=trackingTips.value("origin/"+target,"");
    job->query={{"op","push"},{"repo",origin.at("repo")},{"originBranch",target},
        {"localBranch",version.at("branch")},{"confirmedId",recentOwner()},{"commitCheckout",checkout},
        {"ahead",origin.value("ahead",0)},{"route",toUtf8(job->route())}};
    if(tip.empty())job->query["createOnly"]=true;
    else job->query["reviewedTip"]=tip;
    return job;
}
bool sameCommitPush(const GitJob& job) const {
    auto current=commitPushJob();
    return current && current->path==job.path && current->account==job.account && current->query==job.query;
}
void finishCommitPush(HWND h,GitJob& job,const Json& result) {
    auto head=result.value("commit","");
    auto saved=std::wstring(result.value("signed",false)?L"已在本地签名提交 ":L"已在本地提交 ")+wide(head.substr(0,8))+L"    ·    ";
    if(head.empty() || result.contains("warning") || !sameCommitPush(job)) {
        notice=saved+L"未推送，请先核对工作树、账号和分支";return;
    }
    job.query["committedHead"]=head;
    fetchNotice.dismiss(h);
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job);
    if(answer!=IDOK || !job.result.is_object() || !job.result.value("ok",false)) {
        notice=saved+L"推送未完成    ·    "+(job.result.is_object()?wide(job.result.value("error","请先刷新并核对远程状态")):
            std::wstring(L"无法打开同步窗口"));
        return;
    }
    notice=saved+L"已推送到 origin/"+wide(job.query.value("originBranch",""));
    if(job.result.contains("warning"))notice+=L"    ·    "+wide(job.result.value("warning",""));
    appendLfsStatus(notice,job.result);
}
