// Only the target and display information cross the commit dialog boundary.
// The GitHub profile stays with the transfer job, separate from the Git author.
void commitPushCaption(HWND h,const Json& q) {
    const auto& plan=q.at("pushPlan");
    bool push=IsDlgButtonChecked(h,COMMIT_PUSH)==BST_CHECKED;
    bool empty=q.value("emptyCommit",false);
    SetWindowTextW(h,push?L"确认提交并推送":empty?L"确认空提交":L"确认本地提交");
    set(h,IDOK,push?(empty?L"空提交并推送":L"提交并推送"):empty?L"创建空提交":L"确认提交");
    enabled(h,COMMIT_DESTINATION,push);
    if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return;
    auto detail=plan.value("createOnly",false)?std::wstring(L"将发布新分支及其历史。若远端已有同名分支则停止。"):
        L"将推送 "+displayCount(1+plan.value("ahead",0))+L" 个提交（含本次）。远程分支变化时停止。";
    set(h,INFO,push?detail+L"\r\n不会强制推送。上传 LFS 原件前会另行确认。":
        L"本次仅提交到本地。下次仍按当前工作树的设置提示推送。");
}
// Reserve the optional address and push rows together, taking space from
// the scrolling preview only when the monitor cannot fit a taller dialog.
void layoutCommitReview(HWND h,bool address,bool push) {
    if(!address && !push)return;
    RECT extra{0,0,0,(address?20:0)+(push?40:0)},box{},body{},addressRow{0,0,0,address?20:0};
    MapDialogRect(h,&extra);MapDialogRect(h,&addressRow);
    GetWindowRect(h,&box);
    MONITORINFO monitor{sizeof monitor};
    GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor);
    auto work=monitor.rcWork;
    int height=box.bottom-box.top;
    int grow=std::clamp<int>(work.bottom-work.top-height,0,extra.bottom);
    int shrink=extra.bottom-grow;
    int top=std::clamp<int>(box.top-grow/2,work.top,std::max<int>(work.top,work.bottom-height-grow));
    SetWindowPos(h,nullptr,box.left,top,box.right-box.left,height+grow,SWP_NOZORDER);
    auto area=[&](HWND item){
        RECT r{};GetWindowRect(item,&r);MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
        return r;
    };
    body=area(GetDlgItem(h,BODY_INPUT));
    for(auto item=GetWindow(h,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT)) {
        auto r=area(item);
        int id=GetDlgCtrlID(item);
        if(id==BODY_INPUT)SetWindowPos(item,nullptr,0,0,r.right-r.left,r.bottom-r.top-shrink,SWP_NOMOVE|SWP_NOZORDER);
        else if(r.top>=body.bottom) {
            bool footer=id==INFO || id==REPO_DIVIDER || id==CF_REVIEW || id==IDOK || id==IDCANCEL;
            bool below=id==COMMIT_SIGN_OFF || id==SIGN_ENABLED || id==SIGN_STATUS ||
                id==COMMIT_PUSH || id==COMMIT_DESTINATION;
            int offset=footer?grow:(below?addressRow.bottom:0)-shrink;
            SetWindowPos(item,nullptr,r.left,r.top+offset,0,0,SWP_NOSIZE|SWP_NOZORDER);
        }
    }
}
void showCommitPush(HWND h,const Json& q) {
    const auto& plan=q.at("pushPlan");
    set(h,COMMIT_PUSH,L"提交后推送    ·    "+wide(plan.value("route","")));
    auto target=wide(plan.value("repo",""))+L"    →    origin/"+wide(plan.value("originBranch",""));
    set(h,COMMIT_DESTINATION,target);
    send(h,COMMIT_DESTINATION,EM_SETSEL,0,0);
    send(h,COMMIT_DESTINATION,EM_SCROLLCARET);
    ShowWindow(GetDlgItem(h,COMMIT_PUSH),SW_SHOWNA);
    ShowWindow(GetDlgItem(h,COMMIT_DESTINATION),SW_SHOWNA);
    CheckDlgButton(h,COMMIT_PUSH,BST_CHECKED);
    commitPushCaption(h,q);
}
