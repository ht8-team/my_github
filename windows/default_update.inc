// The menu uses the last branch snapshot. The core resolves it again at
// preview and commit, so a stale menu can never silently change sources.
Json defaultUpdateChoice() {
    auto parent=desktop.forkParent();
    if(!parent.is_object())return desktop.updateSource;
    return {{"kind","parent"},{"repo",desktop.origin.value("repo","")},{"parent",parent},
            {"target",parent.value("repo","")+":"+parent.value("branch","")}};
}
const wchar_t* defaultUpdateProblem(const Json& choice) {
    if(!localMode || localView.detached || desktop.version.value("head","").empty())
        return L"请先切换到有提交的本地分支";
    if(localView.merging() || !localView.amendSha.empty())return L"请先完成当前合并、变基或修改提交";
    if(fetching.job)return L"请等待抓取结束，或先取消抓取";
    if(!choice.is_object())return L"未找到默认分支，请先抓取或手动选择合并来源";
    if(choice.at("kind")=="local" && choice.at("target")==desktop.version.at("branch"))
        return L"当前已在默认分支上";
    if(choice.at("kind")=="parent" && selected>=0 && accounts.at(selected).contains("sshRepo"))
        return L"请切换到 GitHub OAuth 或 Token 账号后再抓取上游";
    return nullptr;
}
void updateFromDefault(HWND h) {
    if(desktop.task.valid())return;
    auto source=defaultUpdateChoice();
    if(auto problem=defaultUpdateProblem(source)){set(h,STATUS,problem);return;}
    if(!localLog && desktop.changeCount){set(h,STATUS,L"请先提交或搁置本地更改，再从默认分支更新");return;}
    auto path=desktop.path,owner=recentOwner();
    auto version=desktop.version;
    if(source.at("kind")=="parent") {
        GitJob job;
        if(selected>=0)job.account=accounts.at(selected);
        job.path=path;job.title=L"抓取上游默认分支";
        job.query={{"op","fetchParentBase"},{"repo",source.at("repo")},{"parent",source.at("parent")},
                   {"version",version},{"confirmedId",job.account.value("id","")}};
        auto current=[&] {
            return localMode && !desktop.task.valid() && path==desktop.path && owner==recentOwner() &&
                version==desktop.version && source==defaultUpdateChoice() && !defaultUpdateProblem(source);
        };
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_TARGET_DIALOG),h,syncTargetProc,(LPARAM)&job)!=IDOK)return;
        if(!current()){set(h,STATUS,L"账号或上游已变化，请重新核对");return;}
        job.query["confirmed"]=true;
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job)!=IDOK)return;
        if(!job.result.value("ok",false)){set(h,STATUS,wide(job.result.value("error","上游抓取失败")));return;}
        if(!current()){set(h,STATUS,L"账号或上游已变化，请重新核对");return;}
        source["tip"]=job.result.at("sha");
    }
    desktop.start(h,{{"op","mergePreview"},{"version",version},{"defaultUpdate",source},
        {"target",source.at("target")},{"targetHead",source.at("tip")},{"remote",source.at("kind")=="origin"},
        {"updatePath",path},{"updateOwner",owner},{"author",desktop.author},{"email",desktop.email}});
}
