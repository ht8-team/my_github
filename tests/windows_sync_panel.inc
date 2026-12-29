void syncTimeWindows(HWND h) {
    auto check=TrackingSyncDriver::require;
    auto arrow=GetDlgItem(h,SYNC_MORE);
    SetActiveWindow(h);SetFocus(arrow);
    check(IsWindowVisible(arrow) && localView.lastFetched>0 &&
          localView.syncTitle.starts_with(L"上次抓取"),__LINE__);
    auto stamp=localView.lastFetched;
    auto absolute=preferences.absolute;
    preferences.absolute=false;
    localView.lastFetched=std::time(nullptr)-321;
    syncPanel.nextUpdate=0;syncPanel.tick(h);
    check(localView.syncTitle.find(L"5 分钟前")!=std::wstring::npos,__LINE__);
    preferences.absolute=absolute;
    localView.lastFetched=stamp;syncPanel.nextUpdate=0;syncPanel.tick(h);
    send(h,SYNC_MORE,BM_CLICK);
    auto panel=syncPanel.panel;
    check(syncPanel.open() && syncPanel.items.size()==2 && GetFocus()==GetDlgItem(panel,GIT_FETCH) &&
          !IsWindowVisible(GetDlgItem(panel,SYNC_PREVIEW)) && !IsWindowVisible(GetDlgItem(panel,SYNC_INCOMING)) && !IsWindowVisible(GetDlgItem(panel,SYNC_OUTGOING)),__LINE__);
    check(snapshot(h,L"sync-last-fetch"),__LINE__);
    send(panel,GIT_FETCH,WM_KEYDOWN,VK_ESCAPE);
    check(!syncPanel.open() && GetFocus()==arrow,__LINE__);
    send(h,SYNC_MORE,BM_CLICK);send(h,SYNC_MORE,BM_CLICK);
    check(!syncPanel.open(),__LINE__);
}
void syncPanelWindows(HWND h,const auto& settle) {
    auto check=TrackingSyncDriver::require;
    auto arrow=GetDlgItem(h,SYNC_MORE);
    auto original=desktop.version;
    auto draft=text(h,LOCAL_SUMMARY);
    auto count=jobs.size();
    SetActiveWindow(h);SetFocus(arrow);
    check(IsWindowVisible(arrow) && !localView.lastFetched && desktop.syncBranch()=="trunk",__LINE__);
    send(h,SYNC_MORE,WM_KEYDOWN,VK_DOWN);
    auto panel=syncPanel.panel;
    auto focus=[&](int id){return GetFocus()==GetDlgItem(panel,id);};
    check(syncPanel.open() && focus(GIT_FETCH) && syncPanel.items.size()==5 && syncPanel.route.find(L"SOCKS5")!=std::wstring::npos &&
        syncPanel.branches.find(L"origin/trunk")!=std::wstring::npos && localView.fetchLabel()==L"暂无抓取记录",__LINE__);
    RECT box{},button{};GetWindowRect(panel,&box);GetWindowRect(arrow,&button);
    check(box.top==button.bottom && box.right==button.right && button.right-button.left==px(h,39),__LINE__);
    send(panel,GIT_FETCH,WM_KEYDOWN,VK_UP);check(focus(RELOAD),__LINE__);
    send(panel,RELOAD,WM_KEYDOWN,VK_TAB);check(focus(GIT_FETCH),__LINE__);
    send(panel,GIT_FETCH,WM_KEYDOWN,VK_DOWN);
    check(focus(SYNC_INCOMING) && snapshot(h,L"sync-options"),__LINE__);
    send(panel,SYNC_INCOMING,WM_KEYDOWN,VK_RETURN);
    check(!syncPanel.open() && settle() && localView.comparing() && localView.compareRemote &&
        localView.compare=="origin/trunk" && localView.incoming && rows.size()==1 && rows.front().at("title")=="Remote",__LINE__);
    SendMessageW(h,WM_CONTEXTMENU,WPARAM(GetDlgItem(h,RELOAD)),-1);
    check(syncPanel.open() && IsWindowVisible(GetDlgItem(panel,SYNC_OUTGOING)),__LINE__);
    send(panel,SYNC_OUTGOING,BM_CLICK);
    check(!syncPanel.open() && settle() && localView.comparing() && !localView.incoming && rows.size()==2 &&
        localView.compare=="origin/trunk" && localView.compareRemote && rows.front().at("title")=="Second" &&
        snapshot(h,L"sync-outgoing"),__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !localLog && desktop.version==original && text(h,LOCAL_SUMMARY)==draft,__LINE__);
    send(h,RELOAD,WM_KEYDOWN,VK_UP);
    check(syncPanel.open() && focus(RELOAD),__LINE__);
    send(panel,RELOAD,WM_KEYDOWN,VK_F5);
    check(!syncPanel.open() && settle() && !localLog && desktop.version==original,__LINE__);
    send(h,SYNC_MORE,BM_CLICK);
    check(syncPanel.open(),__LINE__);
    // Retired routing information must never dispatch a pending command.
    syncPanel.owner="expired";
    send(panel,SYNC_INCOMING,BM_CLICK);
    check(!syncPanel.open() && !desktop.task.valid() && !localLog,__LINE__);
    send(h,SYNC_MORE,BM_CLICK);SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    check(!syncPanel.open() && jobs.size()==count && desktop.version==original && text(h,LOCAL_SUMMARY)==draft &&
        !std::filesystem::exists(std::filesystem::u8path(desktop.path)/".git"/"FETCH_HEAD"),__LINE__);
    std::cout<<"PASS sync dropdown: worktree clock, keyboard, both tracking directions, local refresh and stale account"<<std::endl;
}
