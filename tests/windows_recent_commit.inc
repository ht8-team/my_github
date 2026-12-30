// Use the two real commits in the history fixture. A direct visit must
// select the displayed tip even after browsing an older row.
void recentCommitWindows(HWND h,const auto& settle) {
    auto check=[](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Recent commit failed at "<<line<<", history="<<localLog
                 <<", cursor="<<desktop.cursor<<", rows="<<rows.size()<<std::endl;
        std::exit(450);
    };
    auto link=GetDlgItem(h,LOG_RECENT);
    auto visible=[&]{return IsWindowVisible(GetDlgItem(h,COMMIT_HELP))!=FALSE;};
    auto sha=desktop.version.at("head").get<std::string>();
    auto previous=desktop.draft(h);
    set(h,LOCAL_SUMMARY,L"继续整理仓库列表");
    auto draft=desktop.draft(h);
    check(IsWindowVisible(link) && IsWindowEnabled(link) && recentCommit.sha==sha &&
          text(h,LOG_RECENT).find(L"按更新时间排列仓库")!=std::wstring::npos,__LINE__);
    SetActiveWindow(h);SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    send(h,LOG_RECENT,WM_MOUSEMOVE,0,MAKELPARAM(9,9));
    send(h,LOG_RECENT,WM_MOUSEHOVER,0,MAKELPARAM(9,9));
    auto tip=text(h,COMMIT_HELP);
    check(visible() && tip.starts_with(wide(sha.substr(0,8))) &&
          tip.find(L"Lin Chen")!=tip.npos && tip.find(commitTime(localView.undo))!=tip.npos &&
          tip.find(L"按更新时间排列仓库")!=tip.npos && GetFocus()==GetDlgItem(h,LOCAL_SUMMARY) &&
          snapshot(h,L"recent-hint"),__LINE__);
    send(h,LOG_RECENT,WM_MOUSELEAVE);
    check(!visible() && desktop.draft(h)==draft,__LINE__);
    SetFocus(link);
    send(h,LOG_RECENT,WM_KEYDOWN,VK_F1);
    check(visible() && GetFocus()==link,__LINE__);
    send(h,LOG_RECENT,WM_KEYDOWN,VK_ESCAPE);
    check(!visible(),__LINE__);
    BYTE saved[256]{},ctrl[256]{};ctrl[VK_CONTROL]=0x80;
    check(GetKeyboardState(saved) && SetKeyboardState(ctrl),__LINE__);
    check((send(h,LOG_RECENT,WM_GETDLGCODE,'C')&DLGC_WANTMESSAGE)!=0,__LINE__);
    send(h,LOG_RECENT,WM_KEYDOWN,'C');
    check(SetKeyboardState(saved)!=FALSE,__LINE__);
    CodeDriver{h,patchView}.clipboard(wide(sha));

    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle() && localLog && rows.size()==2 && !IsWindowVisible(link),__LINE__);
    send(h,ITEMS,LB_SETCURSEL,1);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    check(settle() && desktop.cursor==1 && localView.summary.sha!=sha,__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !localLog && recentCommit.current(),__LINE__);

    send(h,LOG_RECENT,BM_CLICK);
    check(desktop.task.valid() && desktop.recentTarget==sha,__LINE__);
    // Simulate a mismatch between the recorded target and the Git result.
    desktop.recentTarget=std::string(sha.size(),'0');
    check(settle() && !localLog && text(h,STATUS).find(L"F5")!=std::wstring::npos &&
          desktop.draft(h)==draft && IsWindowEnabled(link),__LINE__);
    SetFocus(link);
    check((send(h,LOG_RECENT,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE)!=0,__LINE__);
    send(h,LOG_RECENT,WM_KEYDOWN,VK_RETURN);
    check(settle() && localLog && desktop.cursor==0 && localView.summary.sha==sha &&
          !IsWindowVisible(link) && !visible() && GetFocus()==GetDlgItem(h,ITEMS),__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !localLog && desktop.draft(h)==draft && recentCommit.sha==sha,__LINE__);
    desktop.restoreDraft(h,previous);desktop.controls(h);
    std::cout<<"PASS recent commit hint, clipboard, stale result, history target and draft"<<std::endl;
}
