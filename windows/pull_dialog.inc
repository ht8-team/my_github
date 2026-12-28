// Download the PR from the selected base repository, never a contributor URL.
struct PullReview {
    Json pr;
    std::string repo,name,accountId;
    std::wstring route;
    PullChecks* checks;
    bool showChecks=false;
    void watch(HWND h) const {
        // A previous page may still be in flight when this PR is opened.
        checks->ensure(pr,repo,accountId);
        if(checks->task.valid())SetTimer(h,3,100,nullptr);
        else KillTimer(h,3);
    }
    void updateButton(HWND h) const {
        auto info=checks->get(pr);
        auto state=info.value("state","");
        set(h,PULL_CHECKS,showChecks?L"返回说明":checkSummary(info));
        enabled(h,PULL_CHECKS,showChecks || info.value("total",0)>0 || state=="unknown");
    }
    void showBody(HWND h) {
        auto body=pr.value("body","");
        if(body.empty())body="此拉取请求没有填写说明。";
        Reader preview;
        if(!showChecks)preview.open(h,{{"text",body},{"runs",mygh::markdown(body)}});
        else {
            auto info=checks->get(pr);
            Json parts=Json::array();
            auto add=[&](int style,const std::wstring& text){parts.push_back(Json::array({style,toUtf8(text)}));};
            add(1,checkSummary(info)+L"    ·    "+wide(pr.value("sha","").substr(0,8))+L"\n\n");
            if(info.value("state","")=="unknown")
                add(0,L"未能读取检查。请核对账号权限和网络，或在 GitHub 查看。");
            if(info.contains("items")) {
                for(auto& item:info.at("items")) {
                    add(1,checkLabel(item.value("state",""))+L"    ");
                    add(0,wide(item.value("name",""))+L"\n");
                }
                if(size_t(info.value("total",0))>info.at("items").size())
                    add(64,L"\n部分检查未列出，可在 GitHub 查看全部。");
            }
            preview.open(h,{{"text",""},{"runs",parts}});
        }
        updateButton(h);
    }
    std::string url() const {return "https://github.com/"+repo+"/pull/"+pr.value("number","");}
    bool validate(HWND h) {
        name=readField(h,NEW_BRANCH);
        bool exists=desktop.branchTips.contains(name);
        const wchar_t* problem=nullptr;
        if(!mygh::validBranchName(name))problem=L"请填写有效的本地分支名称。";
        else if(!desktop.branchTips.contains(desktop.version.value("branch","")))problem=L"请先切换到有提交的本地分支。";
        else if(exists && desktop.branchTips.at(name)!=pr.at("sha"))problem=L"该分支包含不同的提交，请换一个名称。不会覆盖本地分支。";
        else if(name==desktop.version.value("branch",""))problem=L"当前分支已在此提交。";
        set(h,INFO,problem?problem:exists?L"本地分支已在同一提交。重新核对 PR 后切换。":
            desktop.forkParent().is_object()?L"将从上游仓库抓取该提交并创建本地分支。请先审查代码，再运行项目。":
            L"将从 origin 抓取该提交并创建本地分支。请先审查代码，再运行项目。");
        enabled(h,IDOK,!problem);
        set(h,IDOK,exists?L"切换分支":L"检出分支");
        return !problem;
    }
};
INT_PTR CALLBACK pullProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<PullReview*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<PullReview*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        const auto& pr=form->pr;
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,L"#"+wide(pr.value("number",""))+L"   "+wide(pr.value("title","")));
        send(h,PULL_META,WM_SETFONT,(WPARAM)compactFont,TRUE);
        send(h,PULL_ROUTE,WM_SETFONT,(WPARAM)compactFont,TRUE);
        set(h,PULL_META,wide(pr.value("sha","").substr(0,8))+L"    ·    "+wide(pr.value("author",""))+(pr.value("draft",false)?L"  ·  草稿":L"")+
            L"    "+wide(pr.value("head",""))+L"  →  "+wide(pr.value("base","")));
        set(h,PULL_ROUTE,wide(form->repo)+L"    ·    "+form->route);
        send(h,DETAIL,EM_SETBKGNDCOLOR,0,surface);
        send(h,PULL_CHECKS,WM_SETFONT,(WPARAM)compactFont,TRUE);
        form->watch(h);form->showBody(h);
        std::string target=(desktop.forkParent().is_object()?"upstream-pr-":"pr-")+pr.value("number","");
        if(desktop.branchTips.contains(target) && desktop.branchTips.at(target)!=pr.at("sha"))
            target+="-"+pr.value("sha","").substr(0,8);
        set(h,NEW_BRANCH,wide(target));form->validate(h);
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(form && msg==WM_TIMER && w==3) {
        if(form->checks->poll()){form->watch(h);form->updateButton(h);}
        return TRUE;
    }
    if(!form || msg!=WM_COMMAND)return FALSE;
    switch(LOWORD(w)) {
        case NEW_BRANCH:if(HIWORD(w)==EN_CHANGE)form->validate(h);return TRUE;
        case PULL_CHECKS:
            form->showChecks=!form->showChecks;form->showBody(h);return TRUE;
        case PULL_WEB:browser(h,form->url());return TRUE;
        case PULL_COPY:{
            Reader copy;copy.original=form->url();copy.copy(h,L"已复制拉取请求链接",INFO);return TRUE;
        }
        case IDOK:if(form->validate(h))EndDialog(h,IDOK);return TRUE;
        case IDCANCEL:EndDialog(h,IDCANCEL);return TRUE;
    }
    return FALSE;
}
void reviewPull(HWND h,PullReview& form) {
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(PULL_DIALOG),h,pullProc,(LPARAM)&form)!=IDOK)return;
    GitJob job;
    if(selected>=0)job.account=accounts.at(selected);
    if(!localMode || desktop.task.valid() || form.accountId!=job.account.value("id","") ||
       desktop.contributionRepo()!=form.repo){set(h,STATUS,L"账号或仓库已变化，请重新选择");return;}
    const auto& pr=form.pr;
    auto origin=desktop.origin.value("repo","");
    auto parent=desktop.forkParent();
    job.title=L"抓取 PR #"+wide(pr.value("number",""));job.path=desktop.path;
    job.query={{"op","fetchPull"},{"repo",origin},{"number",pr.at("number")},{"sha",pr.at("sha")},
        {"confirmed",true},{"confirmedId",form.accountId},{"version",desktop.version}};
    if(parent.is_object())job.query["parent"]=parent;
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job)!=IDOK)return;
    if(!job.result.value("ok",false)) {
        auto error=wide(job.result.value("error","抓取失败"));
        set(h,STATUS,error);MessageBoxW(h,error.c_str(),job.title.c_str(),MB_ICONWARNING);return;
    }
    Json checkout={{"op","checkout"},{"target",form.name},{"version",job.query.at("version")},{"confirmed",true}};
    checkout.update({{"pullTip",pr.at("sha")},{"number",pr.at("number")},{"repo",origin},
        {"reuseBranch",desktop.branchTips.contains(form.name)}});
    if(parent.is_object())checkout["parent"]=parent;
    desktop.start(h,std::move(checkout));
}
