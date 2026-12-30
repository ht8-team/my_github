// Exercise a real tracking branch from the native.yml preview repository.
// Only GitHub responses are simulated. Use the normal decoder and controls.
void cleanBranchBadgeWindows(HWND h) {
    auto check=[&](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Branch badge failed at "<<line<<" focus="<<GetDlgCtrlID(GetFocus())<<" visible="
                 <<IsWindowVisible(GetDlgItem(h,BRANCH_BADGE))<<" open="<<hasCurrentPull()<<std::endl;
        std::exit(456);
    };
    const std::string branch="feature/navigation",repo="octo-lab/desktop";
    auto initial=preferences;
    auto status=text(h,STATUS),draft=text(h,LOCAL_SUMMARY);
    auto control=GetDlgItem(h,BRANCH_BADGE),parent=GetDlgItem(h,BRANCH_PICK);
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto record=[&](const Json& list) {
        auto data=mygh::render({{"op","reviewPulls"},{"repo",repo}},list);
        std::vector<Picker::PullRow> loaded;
        for(auto& item:data.at("pulls"))loaded.push_back({item});
        branchPulls.record(h,branch,loaded,Json::object());
    };
    auto key=[&](int id,int vk) {
        check((send(h,id,WM_GETDLGCODE,vk)&DLGC_WANTMESSAGE)!=0,__LINE__);
        send(h,id,WM_KEYDOWN,vk);
    };
    auto copy=[&] {
        BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
        check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
        key(BRANCH_BADGE,'C');
        check(SetKeyboardState(saved)!=FALSE,__LINE__);
    };
    auto copied=[&] {
        check(OpenClipboard(h)!=FALSE,__LINE__);
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto data=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
        bool ok=data && std::wstring_view(data)==L"https://github.com/octo-lab/desktop/pull/72";
        if(data)GlobalUnlock(memory);
        CloseClipboard();return ok;
    };
    check(BranchTarget{branch}.upstream()==branch && !visible(BRANCH_BADGE) && cleanPull.available(h),__LINE__);
    auto single=BranchPullDriver::row(72,repo,branch);
    record(Json::array({BranchPullDriver::row(75,"other/desktop",branch)}));
    check(!hasCurrentPull() && cleanPull.available(h),__LINE__);
    send(h,EMPTY_PR_MORE,BM_CLICK);
    check(cleanPull.open,__LINE__);
    record(Json::array({single}));
    check(!cleanPull.open && !visible(EMPTY_PR_CHOICES) && !visible(EMPTY_PR_MORE) &&
          !visible(EMPTY_ACTION) && visible(TOOL_EDITOR) && branchBadgeReady(h),__LINE__);
    branchPulls.updateChecks(h,Json{{std::string(40,'a'),{{"state","success"}}}});
    check(text(h,BRANCH_BADGE).find(L"#72")!=std::wstring::npos &&
          text(h,BRANCH_BADGE).find(L"通过")!=std::wstring::npos,__LINE__);
    RECT badge{},button{};GetWindowRect(control,&badge);GetWindowRect(parent,&button);
    POINT center{(badge.left+badge.right)/2,(badge.top+badge.bottom)/2};
    ScreenToClient(h,&center);
    check(badge.left>button.left && badge.right<button.right && badge.top>button.top && badge.bottom<button.bottom &&
          ChildWindowFromPointEx(h,center,CWP_SKIPINVISIBLE|CWP_SKIPDISABLED)==control &&
          (GetWindowLongPtrW(control,GWL_STYLE)&WS_TABSTOP),__LINE__);
    auto dc=GetDC(h);
    auto full=labelWidth(dc,text(h,BRANCH_PICK),uiFonts(h).compactBold);
    ReleaseDC(h,dc);
    check(badge.bottom<=button.top+(button.bottom-button.top)/2-px(h,2) &&
          full<=button.right-button.left-px(h,36)-px(h,24),__LINE__);
    SetFocus(parent);key(BRANCH_PICK,VK_F1);
    check(listTips.visible && listTips.list==parent && listTips.content.starts_with(L"feature/navigation") &&
          listTips.content.find(L"origin/feature/navigation")!=std::wstring::npos,__LINE__);
    key(BRANCH_PICK,VK_ESCAPE);check(!listTips.visible,__LINE__);
    auto savedTitle=text(h,BRANCH_PICK);
    set(h,BRANCH_PICK,L"feature/navigation/layout/long-local-name");
    send(h,BRANCH_PICK,WM_MOUSEHOVER);
    check(listTips.visible && listTips.content.starts_with(L"feature/navigation/layout/long-local-name"),__LINE__);
    set(h,BRANCH_PICK,savedTitle);check(!listTips.visible,__LINE__);
    key(BRANCH_PICK,VK_RIGHT);
    check(GetFocus()==control && snapshot(h,L"clean-pr-existing"),__LINE__);
    key(BRANCH_BADGE,VK_F1);
    check(listTips.visible && listTips.list==control && listTips.content.find(L"origin/feature/navigation")!=std::wstring::npos,__LINE__);
    key(BRANCH_BADGE,VK_ESCAPE);
    check(!listTips.visible && GetFocus()==control,__LINE__);
    copy();check(copied(),__LINE__);
    key(BRANCH_BADGE,VK_LEFT);check(GetFocus()==parent,__LINE__);
    record(Json::array({single,BranchPullDriver::row(78,repo,branch,"release")}));
    check(!visible(EMPTY_ACTION) && !branchPulls.canInspect() && text(h,BRANCH_BADGE).find(L"2 个")!=std::wstring::npos,__LINE__);
    key(BRANCH_PICK,VK_RIGHT);
    copy();check(copied() && text(h,STATUS).find(L"多个")!=std::wstring::npos,__LINE__);
    check(OpenClipboard(h)!=FALSE,__LINE__);EmptyClipboard();CloseClipboard();
    check(snapshot(h,L"clean-pr-multiple"),__LINE__);
    key(BRANCH_BADGE,VK_F1);branchPulls.expires=1;branchPulls.expire(h);
    check(!hasCurrentPull() && !visible(BRANCH_BADGE) && !listTips.visible && GetFocus()==parent &&
          cleanPull.available(h) && text(h,BRANCH_BADGE).empty(),__LINE__);
    record(Json::array({single}));record(Json::array());
    check(!visible(BRANCH_BADGE) && cleanPull.available(h) && preferences==initial &&
          text(h,LOCAL_SUMMARY)==draft && fixtureBrowserUrl.empty(),__LINE__);
    set(h,STATUS,status);
    std::cout<<"PASS native PR badge, keyboard, clipboard, open PR suggestions, replacement and expiry"<<std::endl;
}
