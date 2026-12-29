// The modal window, keyboard dispatch and DPAPI storage are real. The probe
// response and GitHub identities are local fixtures. Never open a network route.
struct OptionsDriver {
    int pass=0;
    bool done=false;
    ULONGLONG until=0;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Options check failed at "<<line<<std::endl;std::exit(250);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<OptionsDriver*>(GetPropW(owner,L"OptionsDriver"));
        if(!self || self->done)return;
        require(GetTickCount64()<self->until,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,OPT_NAV))return;
        auto form=reinterpret_cast<OptionsForm*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form)return;
        self->done=true;
        auto select=[&](int id,int index) {
            send(h,id,LB_SETCURSEL,index);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(id,LBN_SELCHANGE),(LPARAM)GetDlgItem(h,id));
        };
        require(form->page==0 && form->choice==0 && IsWindowVisible(GetDlgItem(h,OPT_ADD)),__LINE__);
        auto menu=OptionsForm::accountMenu(0);
        require((GetMenuState(menu,OPT_SWITCH,MF_BYCOMMAND)&MF_GRAYED)!=0,__LINE__);
        DestroyMenu(menu);
        if(self->pass==2) {
            select(OPT_NAV,1);
            require(text(h,AUTHOR_NAME)==L"Lin Chen" && text(h,NEW_BRANCH)==L"team/develop",__LINE__);
            select(OPT_NAV,0);select(ITEMS,1);
            menu=OptionsForm::accountMenu(1);
            require(GetMenuState(menu,OPT_SWITCH,MF_BYCOMMAND)==MF_ENABLED && form->choice==1,__LINE__);
            DestroyMenu(menu);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_DBLCLK),(LPARAM)GetDlgItem(h,ITEMS));return;
        }
        if(!self->pass) {
            require(snapshot(h,L"options-accounts"),__LINE__);
            select(OPT_NAV,3);
            require(text(h,ROUTE_TITLE).find(L"SOCKS5")!=std::wstring::npos && snapshot(h,L"options-network"),__LINE__);
            auto profile=accounts.front();profile["token"]="fixture";profile["key"]="fixture";
            auto route=probeRoute(profile);
            require(route.size()==3 && route.at("host")=="proxy.example.invalid" && route.at("port")==1080,__LINE__);
            std::promise<Json> answer;
            form->task=answer.get_future();answer.set_value({{"ok",true},{"ms",42}});
            SendMessageW(h,WM_TIMER,12,0);
            require(text(h,NETWORK_HINT).find(L"42 ms")!=std::wstring::npos && snapshot(h,L"options-connected"),__LINE__);
            form->choose(h,1);
            require(text(h,ROUTE_TITLE)==L"直连" && text(h,NETWORK_HINT).empty() && selected==0,__LINE__);
            select(OPT_NAV,2);
            require(snapshot(h,L"options-appearance") && OptionsForm::count==15,__LINE__);
            for(int i=0;i<OptionsForm::count;++i) {
                require(IsWindowVisible(GetDlgItem(h,STYLE_FIRST+i))!=FALSE,__LINE__);
                send(h,STYLE_FIRST+i,BM_CLICK);
                require(appliedStyle==i && form->draft.style==i && preferences.style==0 &&
                    blue==fromRgb(mygh::appearance::styles[i].action),__LINE__);
            }
            send(h,STYLE_FIRST+2,BM_CLICK);
            require(snapshot(h,L"options-jade"),__LINE__);
            send(h,dark?OPT_LIGHT:OPT_DARK,BM_CLICK);
            require(dark!=fixtureSystemDark && preferences.theme==prefs::systemDefault,__LINE__);
            send(h,IDCANCEL,BM_CLICK);return;
        }
        select(OPT_NAV,4);
        form->draft.editor=utfPath(externalTools.editors.at(1).program);form->draft.commandPrompt=true;
        select(OPT_NAV,1);
        send(h,OPT_CUSTOM,BM_CLICK);set(h,AUTHOR_NAME,L"Lin Chen");set(h,AUTHOR_EMAIL,L"invalid");
        require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        set(h,AUTHOR_EMAIL,L"lin@example.invalid");set(h,NEW_BRANCH,L"refs/heads/main");
        require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        set(h,NEW_BRANCH,L"team/develop");
        require(IsWindowEnabled(GetDlgItem(h,IDOK)) && snapshot(h,L"options-git"),__LINE__);
        select(OPT_NAV,2);
        form->draft.tabs=8;form->width(h,false);
        send(h,OPT_SPLIT,BM_CLICK);send(h,OPT_ABSOLUTE,BM_CLICK);
        send(h,dark?OPT_DARK:OPT_LIGHT,BM_CLICK);
        send(h,IDOK,BM_CLICK);
    }
};
void preferencesWindows(HWND h) {
    OptionsDriver driver;
    auto require=OptionsDriver::require;
    fixtureSettings=std::filesystem::absolute(dark?L"options-dark":L"options-light");
    require(std::filesystem::create_directory(fixtureSettings),__LINE__);
    require(SetPropW(h,L"OptionsDriver",&driver)!=FALSE,__LINE__);
    for(;driver.pass<3;++driver.pass) {
        BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
        require(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
        send(h,ACCOUNTS,WM_KEYDOWN,VK_OEM_COMMA);
        require(SetKeyboardState(saved)!=FALSE,__LINE__);
        MSG message{};
        require(PeekMessageW(&message,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && message.wParam==APP_OPTIONS,__LINE__);
        driver.until=GetTickCount64()+10000;driver.done=false;
        require(SetTimer(h,96,40,OptionsDriver::tick)!=0,__LINE__);
        DispatchMessageW(&message);
        KillTimer(h,96);
        require(driver.done && dark==fixtureSystemDark && appliedStyle==0,__LINE__);
        if(!driver.pass)require(preferences==prefs::Settings{} && std::filesystem::is_empty(fixtureSettings),__LINE__);
        if(driver.pass==1) {
            require(preferences==prefs::Settings::read(fixtureSettings) && preferences.tabs==8 &&
                preferences.commandPrompt && preferences.editor==utfPath(externalTools.editors.at(1).program) &&
                preferences.absolute && localView.splitDiff && preferences.theme==(dark?prefs::night:prefs::light) &&
                gitSettings().branch=="team/develop" && desktop.author=="Lin Chen" &&
                relativeTime(Json{{"time",1700000000}}).size()==16,__LINE__);
            std::string patch="@@ -1 +1 @@\n-\told\n+\tnew\n";
            patchView.load(h,patch,1,Json::array({-1,1}),"example.cpp");patchView.changeRange(2,2,true);
            require(patchView.lines.at(2).value==L"        new" && patchView.spans.size()==1 &&
                patchView.spans.front().start==8,__LINE__);
            patchView.selectCode(GetDlgItem(h,PATCH_VIEW),true);
            require(patchView.selectedCode()==L"\tnew",__LINE__);
            patchView.textStart.column=3;
            require(patchView.selectedCode()==L"     new" && PatchView::boundary(L"😀x",1,-1)==0 &&
                PatchView::boundary(L"😀x",1,1)==2,__LINE__);
            preferences.tabs=2;patchView.retab(h);
            require(!patchView.hasTextSelection(),__LINE__);
            require(patchView.lines.at(2).value==L"  new" && patchView.preview==patch &&
                patchView.picked()==std::vector<int>{1} && patchView.spans.at(0).start==2,__LINE__);
            preferences.tabs=8;patchView.load(h,"");
        }
    }
    require(selected==1 && gitSettings()==prefs::GitSettings{},__LINE__);
    RemovePropW(h,L"OptionsDriver");
    std::filesystem::remove_all(fixtureSettings);
    preferences={};localView.splitDiff=false;desktop.applyIdentity();
    selectAccount(h,0);
}
