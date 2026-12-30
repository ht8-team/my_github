void cleanPullWindows(HWND h) {
    auto check=[&](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Clean pull check failed at "<<line<<" focus="<<GetDlgCtrlID(GetFocus())
                 <<" open="<<cleanPull.open<<" saved="<<preferences.webPullSuggestion<<std::endl;
        std::exit(455);
    };
    auto before=preferences;
    auto browserBefore=std::exchange(fixtureBrowserUrl,{});
    auto status=text(h,STATUS);
    auto visible=[&]{return cleanPull.open && IsWindowVisible(GetDlgItem(h,EMPTY_PR_CHOICES));};
    auto popup=[&] {
        send(h,EMPTY_PR_MORE,BM_CLICK);
        check(visible() && GetFocus()==GetDlgItem(h,EMPTY_PR_CHOICES) &&
              send(h,EMPTY_PR_CHOICES,LB_GETCURSEL)==int(preferences.webPullSuggestion),__LINE__);
    };
    auto key=[&](int vk) {
        check((send(h,EMPTY_PR_CHOICES,WM_GETDLGCODE,vk)&DLGC_WANTMESSAGE)!=0,__LINE__);
        send(h,EMPTY_PR_CHOICES,WM_KEYDOWN,vk);
    };
    check(cleanPull.available(h) && !before.webPullSuggestion && before==prefs::Settings::read(fixtureSettings),__LINE__);
    RECT main{},arrow{},editor{};
    GetWindowRect(GetDlgItem(h,EMPTY_ACTION),&main);GetWindowRect(GetDlgItem(h,EMPTY_PR_MORE),&arrow);
    GetWindowRect(GetDlgItem(h,TOOL_EDITOR),&editor);
    auto dc=GetDC(h);
    int needed=labelWidth(dc,text(h,TOOL_EDITOR),uiFonts(h).compactFont)+px(h,20);
    ReleaseDC(h,dc);
    check(main.right==arrow.left && arrow.right==editor.right && editor.right-editor.left>=needed,__LINE__);
    SetFocus(GetDlgItem(h,EMPTY_ACTION));
    send(h,EMPTY_ACTION,WM_SYSKEYDOWN,VK_DOWN,1L<<29);
    check(visible(),__LINE__);
    key(VK_DOWN);
    check(!preferences.webPullSuggestion && snapshot(h,L"clean-pr-choice"),__LINE__);
    key(VK_ESCAPE);
    check(!visible() && preferences==before && fixtureBrowserUrl.empty(),__LINE__);
    popup();SetFocus(GetDlgItem(h,LOCAL_SUMMARY));check(!visible(),__LINE__);
    popup();++desktop.revision;key(VK_DOWN);key(VK_RETURN);
    check(!visible() && preferences==before && fixtureBrowserUrl.empty(),__LINE__);
    auto other=before;other.absolute=!other.absolute;
    other.save(fixtureSettings,before);
    popup();key(VK_DOWN);key(VK_RETURN);
    check(!visible() && preferences==before && prefs::Settings::read(fixtureSettings)==other &&
          text(h,STATUS).starts_with(L"无法保存拉取请求操作"),__LINE__);
    before.save(fixtureSettings,other);set(h,STATUS,status);
    popup();key(VK_DOWN);key(VK_RETURN);
    check(!visible() && GetFocus()==GetDlgItem(h,EMPTY_ACTION) && preferences.webPullSuggestion &&
          prefs::Settings::read(fixtureSettings)==preferences && fixtureBrowserUrl.empty() &&
          text(h,EMPTY_ACTION)==L"创建拉取请求" && snapshot(h,L"clean-pr-web"),__LINE__);
    auto base=desktop.defaultBranch;
    desktop.defaultBranch="other";
    send(h,EMPTY_ACTION,BM_CLICK);check(fixtureBrowserUrl.empty(),__LINE__);
    desktop.defaultBranch=base;
    send(h,EMPTY_ACTION,BM_CLICK);
    check(fixtureBrowserUrl=="https://github.com/octo-lab/desktop/compare/main...feature%2Fnavigation?expand=1",__LINE__);
    fixtureBrowserUrl.clear();
    popup();
    auto pt=MAKELPARAM(px(h,45),px(h,18));
    send(h,EMPTY_PR_CHOICES,WM_LBUTTONDOWN,MK_LBUTTON,pt);
    send(h,EMPTY_PR_CHOICES,WM_LBUTTONUP,0,pt);
    check(!visible() && preferences==before && prefs::Settings::read(fixtureSettings)==before &&
          fixtureBrowserUrl.empty() && localView.suggestions.front().command==PR_PREVIEW,__LINE__);
    popup();
    auto side=std::exchange(panes.side,500);
    preferences.textSize=14;fonts(h,false);
    // 820 is the minimum tracking width. Grow first so WM_SIZE is real,
    // then capture the tightest layout at the original window size.
    check(SetWindowPos(h,nullptr,0,0,860,530,SWP_NOMOVE|SWP_NOZORDER) && !visible(),__LINE__);
    check(SetWindowPos(h,nullptr,0,0,820,530,SWP_NOMOVE|SWP_NOZORDER)!=FALSE,__LINE__);
    RECT settings{};GetWindowRect(GetDlgItem(h,TOOL_SETTINGS),&settings);
    GetWindowRect(GetDlgItem(h,TOOL_EDITOR),&editor);
    check(!visible() && settings.right<editor.left && snapshot(h,L"clean-large-small"),__LINE__);
    preferences=before;panes.side=side;fonts(h,false);arrange(h);
    cleanBranchBadgeWindows(h);
    fixtureBrowserUrl=std::move(browserBefore);
    std::cout<<"PASS clean pull menu, preference conflict, guarded browser dispatch and compact layout"<<std::endl;
}
