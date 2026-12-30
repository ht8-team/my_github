// Drive the main dialog (disabled controls redirect pointer input to its
// client area). Verify that hints never dispatch or alter a commit.
void commitButtonWindows(HWND h,bool files) {
    auto check=[](bool ok,int line) {
        if(!ok) {
            std::cerr<<"Commit button failed at "<<line<<", state="<<int(commitButton.state)
                     <<", hint="<<IsWindowVisible(GetDlgItem(GetActiveWindow(),COMMIT_HELP))<<std::endl;
            std::exit(449);
        }
    };
    auto hint=GetDlgItem(h,COMMIT_HELP),button=GetDlgItem(h,LOCAL_COMMIT);
    auto body=GetDlgItem(h,LOCAL_BODY);
    auto visible=[&]{return IsWindowVisible(hint)!=FALSE;};
    auto previous=desktop.draft(h);
    auto selection=localView.choices;
    auto version=desktop.version;
    auto status=text(h,STATUS);
    if(files)set(h,LOCAL_SUMMARY,L"更新工作区的仓库排序");
    set(h,LOCAL_BODY,L"保留置顶顺序");
    SetFocus(body);send(h,LOCAL_BODY,EM_SETSEL,1,3);
    auto target=files?CommitButton::Files:CommitButton::Summary;
    check(commitButton.state==target && !IsWindowEnabled(button),__LINE__);
    RECT rect{};GetWindowRect(button,&rect);
    POINT pt{rect.left+8,rect.top+8};ScreenToClient(h,&pt);
    auto xy=MAKELPARAM(pt.x,pt.y);
    SendMessageW(h,WM_MOUSEMOVE,0,xy);
    SendMessageW(h,WM_MOUSEHOVER,0,xy);
    check(visible() && GetFocus()==body && text(h,COMMIT_HELP).find(files?L"勾选":L"Ctrl+G")!=std::wstring::npos,__LINE__);
    RECT tip{},owner{};GetWindowRect(hint,&tip);GetWindowRect(h,&owner);
    check(tip.left>rect.right && tip.right<=owner.right && tip.bottom==rect.bottom &&
        snapshot(h,files?L"commit-help-files":L"commit-help-summary"),__LINE__);
    SendMessageW(h,WM_MOUSEMOVE,0,MAKELPARAM(1,1));
    check(!visible(),__LINE__);
    BYTE saved[256]{},ctrl[256]{};ctrl[VK_CONTROL]=0x80;
    check(GetKeyboardState(saved) && SetKeyboardState(ctrl),__LINE__);
    send(h,LOCAL_BODY,WM_KEYDOWN,VK_RETURN);
    send(h,LOCAL_BODY,WM_CHAR,L'\n');
    check(SetKeyboardState(saved) && visible() && !commitButton.mouse && GetFocus()==body &&
        text(h,LOCAL_BODY)==L"保留置顶顺序" && send(h,LOCAL_BODY,EM_GETSEL)==MAKELONG(1,3),__LINE__);
    send(h,LOCAL_BODY,WM_KEYDOWN,VK_ESCAPE);
    check(!visible() && GetFocus()==body,__LINE__);
    send(h,LOCAL_BODY,WM_KEYDOWN,VK_F1);
    check(visible(),__LINE__);
    set(h,LOCAL_SUMMARY,L"说明当前改动");
    check(!visible() && !desktop.task.valid() && text(h,STATUS)==status,__LINE__);
    if(!files) {
        check(commitButton.state==CommitButton::Ready && !commitButton.overflow(h),__LINE__);
        auto branch=std::string("feature/windows/commit-action/keep-the-complete-branch-name-visible-when-the-sidebar-is-narrow");
        desktop.version["branch"]=branch;desktop.commitLabels(h);
        check(commitButton.overflow(h) && text(h,LOCAL_COMMIT).ends_with(wide(branch)),__LINE__);
        send(h,LOCAL_COMMIT,WM_MOUSEMOVE,0,MAKELPARAM(9,9));
        send(h,LOCAL_COMMIT,WM_MOUSEHOVER,0,MAKELPARAM(9,9));
        check(visible() && text(h,COMMIT_HELP).ends_with(wide(branch)) &&
            commitButton.wrapped.find(L"\r\n")!=std::wstring::npos && snapshot(h,L"commit-help-branch"),__LINE__);
        send(h,LOCAL_COMMIT,WM_MOUSELEAVE);
        check(!visible(),__LINE__);
        desktop.version=version;desktop.commitLabels(h);
    }
    desktop.restoreDraft(h,previous);desktop.controls(h);
    check(desktop.draft(h)==previous && desktop.version==version && localView.choices==selection &&
          !visible() && !desktop.task.valid(),__LINE__);
}
