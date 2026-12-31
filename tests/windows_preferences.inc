// The modal window, keyboard dispatch and DPAPI storage are real. The probe
// response and GitHub identities are local fixtures. Never open a network route.
struct OptionsDriver {
    int pass=0;
    bool done=false;
    ULONGLONG until=0;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Options check failed at "<<line<<std::endl;std::exit(250);}
    }
    static void CALLBACK profilesTick(HWND owner,UINT,UINT_PTR timer,DWORD) {
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        require(h && h!=owner && GetDlgItem(h,PROFILE_HEADING),__LINE__);
        KillTimer(owner,timer);
        auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
        auto title=[&](const wchar_t* name){return text(h,PROFILE_HEADING).find(name)!=std::wstring::npos;};
        const std::wstring lin=L"101+lin-demo@users.noreply.github.com",cloud=L"102+cloud-demo@users.noreply.github.com";
        if(timer==303) {
            require(title(L"cloud-demo") && text(h,AUTHOR_EMAIL)==cloud,__LINE__);
            send(h,OPT_CUSTOM,BM_CLICK);
            require(!IsWindowEnabled(GetDlgItem(h,AUTHOR_EMAIL)),__LINE__);
            send(h,IDCANCEL,BM_CLICK);return;
        }
        require(selected==0 && title(L"lin-demo") && text(h,AUTHOR_NAME)==L"Lin Chen" &&
            send(h,ITEMS,LB_GETCOUNT)==3 && visible(COMMIT_NOREPLY),__LINE__);
        if(timer==301) {
            require(text(h,AUTHOR_EMAIL)==lin,__LINE__);
            set(h,AUTHOR_NAME,L"临时署名");
        }
        set(h,QUERY,L"CLOUD");
        require(title(L"cloud-demo") && send(h,ITEMS,LB_GETCOUNT)==1 &&
            IsDlgButtonChecked(h,OPT_CUSTOM)==BST_UNCHECKED,__LINE__);
        send(h,COMMIT_NOREPLY,BM_CLICK);
        require(text(h,AUTHOR_NAME)==L"cloud-demo" && text(h,AUTHOR_EMAIL)==cloud,__LINE__);
        set(h,AUTHOR_NAME,L"Cloud Team");
        if(timer==301) {
            send(h,PROFILE_CLEAR,BM_CLICK);
            set(h,AUTHOR_EMAIL,lin);
            require(text(h,COMMIT_EMAIL_WARNING).find(L"ID")!=std::wstring::npos &&
                IsWindowEnabled(GetDlgItem(h,IDOK)) && snapshot(h,L"commit-profiles-warning"),__LINE__);
            set(h,AUTHOR_EMAIL,L"broken");
            set(h,QUERY,L"研发");
            require(title(L"lin-demo") && text(h,AUTHOR_NAME)==L"临时署名" && visible(PROFILE_ISSUE) &&
                !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            set(h,QUERY,L"missing-profile");
            require(visible(OPT_EMPTY) && !visible(COMMIT_NOREPLY) && !IsWindowEnabled(GetDlgItem(h,OPT_CUSTOM)),__LINE__);
            send(h,PROFILE_ISSUE,BM_CLICK);
            require(title(L"cloud-demo") && text(h,QUERY).empty() && text(h,AUTHOR_EMAIL)==L"broken",__LINE__);
            send(h,PROFILE_RESET,BM_CLICK);
            require(!visible(PROFILE_ISSUE) && text(h,AUTHOR_NAME).empty() && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            set(h,QUERY,L"本地档案");
            require(!visible(COMMIT_NOREPLY) && title(L"本地档案"),__LINE__);
            set(h,QUERY,L"cloud");
            send(h,COMMIT_NOREPLY,BM_CLICK);set(h,AUTHOR_NAME,L"Cloud Team");
        }
        set(h,AUTHOR_EMAIL,lin);send(h,COMMIT_NOREPLY,BM_CLICK);
        set(h,QUERY,L"Team");require(title(L"cloud-demo"),__LINE__);
        set(h,QUERY,L"102+cloud");require(title(L"cloud-demo"),__LINE__);
        send(h,PROFILE_CLEAR,BM_CLICK);
        require(text(h,AUTHOR_NAME)==L"Cloud Team" && text(h,AUTHOR_EMAIL)==cloud &&
            text(h,COMMIT_EMAIL_WARNING).empty() && text(h,PROFILE_PREVIEW).find(cloud)!=std::wstring::npos &&
            !visible(PROFILE_ISSUE) && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        if(timer==302)require(snapshot(h,L"commit-profiles"),__LINE__);
        send(h,IDOK,BM_CLICK);
    }
    static void openProfiles(HWND h,UINT_PTR timer) {
        require(SetTimer(h,timer,80,profilesTick)!=0,__LINE__);
        if(timer==303)SendMessageW(h,WM_COMMAND,COMMIT_PROFILES,0);
        else {
            require(IsWindowVisible(GetDlgItem(h,COMMIT_PROFILES))!=FALSE,__LINE__);
            send(h,COMMIT_PROFILES,BM_CLICK);
        }
        KillTimer(h,timer);
    }
    static void CALLBACK signingTick(HWND owner,UINT,UINT_PTR timer,DWORD) {
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        require(h && h!=owner && GetDlgItem(h,SIGN_CREATE),__LINE__);
        KillTimer(owner,timer);
        if(timer==93) {
            require(!IsWindowEnabled(GetDlgItem(h,SIGN_CREATE)) && IsWindowEnabled(GetDlgItem(h,SIGN_COPY)) &&
                text(h,BODY_INPUT)==wide(gitSettings().key.publicKey) && snapshot(h,L"signing"),__LINE__);
            send(h,SIGN_COPY,BM_CLICK);
            require(text(h,SIGN_COPY)==L"已复制",__LINE__);
            send(h,SIGN_ENABLED,BM_CLICK);
            send(h,IDCANCEL,BM_CLICK);
        } else {
            require(!IsWindowEnabled(GetDlgItem(h,SIGN_ENABLED)),__LINE__);
            send(h,SIGN_CREATE,BM_CLICK);
            require(IsDlgButtonChecked(h,SIGN_ENABLED)==BST_CHECKED && !IsWindowEnabled(GetDlgItem(h,SIGN_COPY)) &&
                text(h,SIGN_FINGERPRINT).starts_with(L"SHA256:") && gitSettings().key.empty(),__LINE__);
            if(timer==92)require(snapshot(h,L"signing-created"),__LINE__);
            send(h,timer==91?IDCANCEL:IDOK,BM_CLICK);
        }
    }
    static void openSigning(HWND h,UINT_PTR timer) {
        require(IsWindowVisible(GetDlgItem(h,OPT_SIGNING)) && SetTimer(h,timer,80,signingTick),__LINE__);
        send(h,OPT_SIGNING,BM_CLICK);
        KillTimer(h,timer);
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
        require((GetMenuState(menu,OPT_SWITCH,MF_BYCOMMAND)&MF_GRAYED)!=0 &&
            GetMenuState(menu,ACCOUNT_REPOS,MF_BYCOMMAND)==MF_ENABLED &&
            GetMenuState(menu,COMMIT_PROFILES,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
        DestroyMenu(menu);
        auto checkFormat=[&](int id,int count,int command,const wchar_t* example) {
            auto field=form->format(id);
            auto list=field.menu();
            require(IsWindowVisible(GetDlgItem(h,id)) && GetMenuItemCount(list)==count,__LINE__);
            int checked=0;
            for(int k=1;k<=count;++k)if(GetMenuState(list,k,MF_BYCOMMAND)&MF_CHECKED)++checked;
            wchar_t label[80]{};
            require(checked==1 && GetMenuStringW(list,command,label,80,MF_BYCOMMAND)>0 && std::wstring(label)==example,__LINE__);
            DestroyMenu(list);
            field.display(h,command);
            field.display(h,0);
            require(text(h,id)==example,__LINE__);
            list=field.menu();
            require((GetMenuState(list,command,MF_BYCOMMAND)&MF_CHECKED)!=0,__LINE__);
            DestroyMenu(list);
        };
        if(!self->pass)require(snapshot(h,L"options-accounts"),__LINE__);
        require(!IsWindowVisible(GetDlgItem(h,OPT_INDICATORS)) && !IsWindowVisible(GetDlgItem(h,OPT_REOPEN)),__LINE__);
        select(OPT_NAV,7);
        using Policy=prefs::SwitchPolicy;
        RECT nav{},last{};GetClientRect(GetDlgItem(h,OPT_NAV),&nav);
        require(send(h,OPT_NAV,LB_GETITEMRECT,7,(LPARAM)&last)!=LB_ERR && last.bottom<=nav.bottom &&
            text(h,HEADING)==L"提示" && IsWindowVisible(GetDlgItem(h,OPT_SWITCH_ASK)) &&
            IsDlgButtonChecked(h,self->pass==2?OPT_SWITCH_LEAVE:OPT_SWITCH_ASK)==BST_CHECKED &&
            IsDlgButtonChecked(h,OPT_SUMMARY_WARN)==(self->pass==2?BST_UNCHECKED:BST_CHECKED),__LINE__);
        if(self->pass!=2) {
            if(!self->pass)require(snapshot(h,L"options-prompts"),__LINE__);
            send(h,OPT_SWITCH_BRING,BM_CLICK);
            require(form->draft.forAccount(settingsOwner()).switchPolicy==Policy::bring &&
                text(h,OPT_SWITCH_HINT).find(L"覆盖")!=std::wstring::npos,__LINE__);
            send(h,OPT_SWITCH_LEAVE,BM_CLICK);
            send(h,OPT_SUMMARY_WARN,BM_CLICK);
            auto edited=form->draft.forAccount(settingsOwner());
            require(edited.switchPolicy==Policy::leave && !edited.warnLongSummary &&
                gitSettings().switchPolicy==Policy::ask && gitSettings().warnLongSummary &&
                text(h,OPT_SWITCH_HINT).find(L"Ctrl+H")!=std::wstring::npos,__LINE__);
            if(!self->pass)require(snapshot(h,L"options-prompts-leave"),__LINE__);
        }
        select(OPT_NAV,6);
        require(!IsWindowVisible(GetDlgItem(h,OPT_SWITCH_ASK)) && !IsWindowVisible(GetDlgItem(h,OPT_SUMMARY_WARN)),__LINE__);
        require(text(h,HEADING)==L"高级" && IsWindowVisible(GetDlgItem(h,OPT_INDICATORS_SAMPLE)) &&
            IsDlgButtonChecked(h,OPT_INDICATORS)==(self->pass==2?BST_UNCHECKED:BST_CHECKED) &&
            form->draft.repositoryIndicators==(self->pass!=2),__LINE__);
        if(self->pass!=2) {
            if(!self->pass)require(snapshot(h,L"options-advanced"),__LINE__);
            send(h,OPT_INDICATORS,BM_CLICK);
            require(!form->draft.repositoryIndicators && preferences.repositoryIndicators &&
                text(h,OPT_INDICATORS_KEY).find(L"手动")!=std::wstring::npos,__LINE__);
            if(!self->pass)require(snapshot(h,L"options-advanced-manual"),__LINE__);
        }
        require(IsWindowVisible(GetDlgItem(h,OPT_REOPEN)) && form->draft.reopenRepository==(self->pass!=2) &&
            IsDlgButtonChecked(h,OPT_REOPEN)==(self->pass==2?BST_UNCHECKED:BST_CHECKED),__LINE__);
        select(OPT_NAV,5);
        require(text(h,HEADING)==L"辅助功能" && IsWindowVisible(GetDlgItem(h,OPT_LINK_SAMPLE)) &&
            IsWindowVisible(GetDlgItem(h,OPT_MARKS_SAMPLE)) && !IsWindowVisible(GetDlgItem(h,OPT_REOPEN)) &&
            IsDlgButtonChecked(h,OPT_UNDERLINE)==(self->pass==2?BST_UNCHECKED:BST_CHECKED) &&
            IsDlgButtonChecked(h,OPT_MARKS)==(self->pass==2?BST_UNCHECKED:BST_CHECKED),__LINE__);
        if(self->pass!=2) {
            require(IsDlgButtonChecked(h,OPT_SIZE_STANDARD)==BST_CHECKED && preferences.textSize==13,__LINE__);
            if(!self->pass) {
                require(snapshot(h,L"options-accessibility"),__LINE__);
                send(h,OPT_SIZE_LARGE,BM_CLICK);
                require(form->draft.textSize==14 && preferences.textSize==13 &&
                        IsDlgButtonChecked(h,OPT_SIZE_LARGE)==BST_CHECKED &&
                        snapshot(h,L"options-accessibility-large"),__LINE__);
            }
            SetFocus(GetDlgItem(h,OPT_UNDERLINE));
            send(h,OPT_UNDERLINE,WM_KEYDOWN,VK_SPACE);send(h,OPT_UNDERLINE,WM_KEYUP,VK_SPACE);
            require(!form->draft.underlineLinks && form->draft.showDiffCheckMarks && preferences.underlineLinks,__LINE__);
            send(h,OPT_MARKS,BM_CLICK);
            require(!form->draft.showDiffCheckMarks && preferences.showDiffCheckMarks &&
                snapshot(h,L"options-accessibility-compact"),__LINE__);
        }
        if(self->pass==2) {
            select(OPT_NAV,6);
            require(!IsWindowVisible(GetDlgItem(h,OPT_MARKS)) && !IsWindowVisible(GetDlgItem(h,OPT_LINK_SAMPLE)) &&
                    !IsWindowVisible(GetDlgItem(h,OPT_SIZE_LARGE)),__LINE__);
            require(IsDlgButtonChecked(h,OPT_FOCUS_REFRESH)==BST_UNCHECKED && !form->draft.refreshOnFocus,__LINE__);
            select(OPT_NAV,2);
            require(text(h,OPT_DATE)==L"October 19th, 2017" && text(h,OPT_TIME)==L"2:30:45 pm" &&
                    text(h,OPT_NUMBER)==L"1.234.567,89",__LINE__);
            select(OPT_NAV,1);
            require(IsDlgButtonChecked(h,OPT_AUTO_LFS)==BST_UNCHECKED && !form->draft.autoLfs,__LINE__);
            require(text(h,AUTHOR_NAME)==L"Lin Chen" && text(h,NEW_BRANCH)==L"team/develop",__LINE__);
            require(gitSettings().sign && !gitSettings().key.empty(),__LINE__);
            openSigning(h,93);
            require(form->draft==preferences,__LINE__);
            Json confirm={{"version",{{"branch","main"}}},{"message","修复仓库列表的显示顺序"},
                {"author","Lin Chen"},{"email","lin@example.invalid"},{"signingPolicy",{{"required",true}}}};
            auto dlg=CreateDialogParamW(app,MAKEINTRESOURCEW(COMMIT_DIALOG),h,confirmCommit,(LPARAM)&confirm);
            require(dlg && IsDlgButtonChecked(dlg,SIGN_ENABLED)==BST_CHECKED &&
                !IsWindowEnabled(GetDlgItem(dlg,SIGN_ENABLED)) && IsWindowEnabled(GetDlgItem(dlg,IDOK)) &&
                snapshot(dlg,L"signing-commit"),__LINE__);
            DestroyWindow(dlg);
            confirm["signingPolicy"]["expected"]="different";
            dlg=CreateDialogParamW(app,MAKEINTRESOURCEW(COMMIT_DIALOG),h,confirmCommit,(LPARAM)&confirm);
            require(dlg && !IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
            DestroyWindow(dlg);
            std::cout<<"PASS SSH signing options, isolation and required commit confirmation"<<std::endl;
            select(OPT_NAV,0);select(ITEMS,1);
            openProfiles(h,303);
            require(form->draft==preferences && selected==0 && form->choice==1,__LINE__);
            menu=OptionsForm::accountMenu(1);
            require(GetMenuState(menu,OPT_SWITCH,MF_BYCOMMAND)==MF_ENABLED && form->choice==1,__LINE__);
            DestroyMenu(menu);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_DBLCLK),(LPARAM)GetDlgItem(h,ITEMS));return;
        }
        select(OPT_NAV,6);
        send(h,OPT_REOPEN,BM_CLICK);
        require(!form->draft.reopenRepository && preferences.reopenRepository,__LINE__);
        if(!self->pass) {
            select(OPT_NAV,3);
            require(!IsWindowVisible(GetDlgItem(h,OPT_REOPEN)) && text(h,ROUTE_TITLE).find(L"SOCKS5")!=std::wstring::npos && snapshot(h,L"options-network"),__LINE__);
            auto profile=accounts.front();profile["token"]="fixture";profile["key"]="fixture";
            auto route=probeRoute(profile);
            require(route.size()==3 && route.at("host")=="proxy.example.invalid" && route.at("port")==1080,__LINE__);
            std::promise<Json> answer;
            form->task=answer.get_future();answer.set_value({{"ok",true},{"ms",42}});
            SendMessageW(h,WM_TIMER,12,0);
            require(text(h,NETWORK_HINT).find(L"42 ms")!=std::wstring::npos && snapshot(h,L"options-connected"),__LINE__);
            form->choose(h,1);
            require(text(h,ROUTE_TITLE)==L"直连" && text(h,NETWORK_HINT).empty() && selected==0,__LINE__);
            select(OPT_NAV,1);
            send(h,COMMIT_NOREPLY,BM_CLICK);
            require(form->choice==1 && selected==0 && text(h,AUTHOR_NAME)==L"lin-demo" &&
                text(h,AUTHOR_EMAIL)==L"101+lin-demo@users.noreply.github.com" && !gitSettings().custom() &&
                !form->draft.forAccount("102").custom(),__LINE__);
            set(h,AUTHOR_NAME,L"Lin Chen");
            set(h,AUTHOR_EMAIL,L"102+cloud-demo@users.noreply.github.com");
            require(IsWindowVisible(GetDlgItem(h,COMMIT_EMAIL_WARNING)) && snapshot(h,L"options-email-warning"),__LINE__);
            send(h,COMMIT_NOREPLY,BM_CLICK);
            require(text(h,AUTHOR_NAME)==L"Lin Chen" && !IsWindowVisible(GetDlgItem(h,COMMIT_EMAIL_WARNING)) &&
                form->draft.forAccount("101").email=="101+lin-demo@users.noreply.github.com" &&
                snapshot(h,L"options-email-private"),__LINE__);
            openProfiles(h,301);
            require(form->choice==1 && selected==0 && text(h,AUTHOR_NAME)==L"临时署名" &&
                form->draft.forAccount("102").name=="Cloud Team" && preferences.git.empty(),__LINE__);
            select(OPT_NAV,2);
            require(!IsWindowVisible(GetDlgItem(h,COMMIT_NOREPLY)) && !IsWindowVisible(GetDlgItem(h,COMMIT_EMAIL_WARNING)),__LINE__);
            require(IsWindowVisible(GetDlgItem(h,OPT_WORKTREES)) && !form->draft.alwaysTrees,__LINE__);
            send(h,OPT_WORKTREES,BM_CLICK);
            require(form->draft.alwaysTrees && !preferences.alwaysTrees,__LINE__);
            require(snapshot(h,L"options-appearance") && OptionsForm::count==15 &&
                    text(h,OPT_DATE)==L"2017-10-19" && text(h,OPT_TIME)==L"14:30" && text(h,OPT_NUMBER)==L"1234567.89",__LINE__);
            checkFormat(OPT_DATE,16,6,L"19.10.2017");
            checkFormat(OPT_TIME,8,8,L"2.30 pm");
            checkFormat(OPT_NUMBER,6,6,L"1 234 567,89");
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
        require(IsWindowVisible(GetDlgItem(h,OPT_FOCUS_REFRESH)) && IsDlgButtonChecked(h,OPT_FOCUS_REFRESH)==BST_CHECKED,__LINE__);
        send(h,OPT_FOCUS_REFRESH,BM_CLICK);
        require(preferences.refreshOnFocus && !form->draft.refreshOnFocus,__LINE__);
        select(OPT_NAV,4);
        form->draft.editor=utfPath(externalTools.editors.at(1).program);form->draft.commandPrompt=true;
        select(OPT_NAV,1);
        send(h,OPT_CUSTOM,BM_CLICK);set(h,AUTHOR_NAME,L"Lin Chen");set(h,AUTHOR_EMAIL,L"invalid");
        require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        set(h,AUTHOR_EMAIL,L"lin@example.invalid");set(h,NEW_BRANCH,L"refs/heads/main");
        require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        set(h,NEW_BRANCH,L"team/develop");
        require(IsWindowVisible(GetDlgItem(h,OPT_AUTO_LFS)) && IsDlgButtonChecked(h,OPT_AUTO_LFS)==BST_CHECKED,__LINE__);
        send(h,OPT_AUTO_LFS,BM_CLICK);
        require(!form->draft.autoLfs && preferences.autoLfs,__LINE__);
        openSigning(h,91);
        require(form->draft.forAccount(settingsOwner()).key.empty(),__LINE__);
        openSigning(h,92);
        require(form->draft.forAccount(settingsOwner()).sign && gitSettings().key.empty(),__LINE__);
        auto signedProfile=form->draft.forAccount("101");
        openProfiles(h,302);
        require(form->draft.forAccount("101")==signedProfile && text(h,AUTHOR_EMAIL)==L"lin@example.invalid" &&
            form->draft.forAccount("102").email=="102+cloud-demo@users.noreply.github.com" &&
            !preferences.forAccount("102").custom(),__LINE__);
        require(IsWindowEnabled(GetDlgItem(h,IDOK)) && snapshot(h,L"options-git"),__LINE__);
        select(OPT_NAV,2);
        form->draft.tabs=8;form->width(h,false);
        send(h,OPT_WORKTREES,BM_CLICK);send(h,OPT_SPLIT,BM_CLICK);send(h,OPT_ABSOLUTE,BM_CLICK);
        checkFormat(OPT_DATE,16,2,L"October 19th, 2017");
        checkFormat(OPT_TIME,8,5,L"2:30:45 pm");
        checkFormat(OPT_NUMBER,6,4,L"1.234.567,89");
        require(snapshot(h,L"options-formatting"),__LINE__);
        send(h,dark?OPT_DARK:OPT_LIGHT,BM_CLICK);
        send(h,IDOK,BM_CLICK);
    }
};
void preferencesWindows(HWND h) {
    OptionsDriver driver;
    auto require=OptionsDriver::require;
    require(changeTabNumber(L"变更  1 234 567")==L"1 234 567" && changeTabNumber(L"变更  0")==L"0",__LINE__);
    const Json record={{"time",1700000000}};
    require(relativeTime(record,1700000000)==L"刚刚" && relativeTime(record,1700000060)==L"1 分钟前" &&
        relativeTime(record,1700604799)==L"6 天前" && relativeTime(record,1700604800)==commitTime(record,false) &&
        relativeTime(record,1699999939)==commitTime(record) && commitTime(record).size()==16 &&
        relativeTime(Json{{"time",-1}})==L"时间未知",__LINE__);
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
                !preferences.underlineLinks && !preferences.showDiffCheckMarks &&
                preferences.commandPrompt && preferences.editor==utfPath(externalTools.editors.at(1).program) &&
                !preferences.repositoryIndicators && !preferences.refreshOnFocus && !preferences.reopenRepository && !preferences.autoLfs && preferences.alwaysTrees && preferences.absolute && localView.splitDiff && preferences.theme==(dark?prefs::night:prefs::light) &&
                gitSettings().switchPolicy==prefs::SwitchPolicy::leave && !gitSettings().warnLongSummary &&
                gitSettings().branch=="team/develop" && desktop.author=="Lin Chen" &&
                preferences.formats==fmt::Formats{"MMMM do, yyyy","h:mm:ss aaa","#.##0,0"} &&
                relativeTime(record)==commitTime(record) && displayCount(12345)==L"12.345" &&
                pictureSize(1536)==L"1,50 KiB" && sizeChange(100000,100001).find(L"<0,01%")!=std::wstring::npos,__LINE__);
            std::string patch="@@ -1 +1 @@\n-\told\n+\tnew\n";
            patchView.load(h,patch,1,Json::array({-1,1}),"example.cpp");patchView.changeRange(2,2,true);
            require(patchView.lines.at(2).value==L"        new" && patchView.spans.size()==1 &&
                patchView.spans.front().start==8,__LINE__);
            patchView.selectCode(GetDlgItem(h,PATCH_VIEW),true);
            require(patchView.selectedCode()==L"\tnew",__LINE__);
            patchView.textStart.column=3;
            PatchView::CodeStops stops;
            stops.build(L"😀x");
            require(patchView.selectedCode()==L"     new" && stops.boundary(1,-1)==0 &&
                stops.boundary(1,1)==2,__LINE__);
            preferences.tabs=2;patchView.retab(h);
            require(!patchView.hasTextSelection(),__LINE__);
            require(patchView.lines.at(2).value==L"  new" && patchView.preview==patch &&
                patchView.picked()==std::vector<int>{1} && patchView.spans.at(0).start==2,__LINE__);
            preferences.tabs=8;patchView.load(h,"");
        }
    }
    prefs::GitSettings cloud;
    cloud.name="Cloud Team";cloud.email="102+cloud-demo@users.noreply.github.com";
    require(selected==1 && gitSettings()==cloud && preferences.forAccount("101").sign &&
        preferences.forAccount("101").branch=="team/develop" && !preferences.forAccount("0").custom(),__LINE__);
    std::cout<<"PASS commit profiles: search, hidden errors, drafts, cancellation, signing isolation and DPAPI reload"<<std::endl;
    RemovePropW(h,L"OptionsDriver");
    std::filesystem::remove_all(fixtureSettings);
    preferences={};localView.splitDiff=false;desktop.applyIdentity(h);
    selectAccount(h,0);
}

// Toggle one option through the actual modal and verify the encrypted record.
struct OptionDriver {
    int option;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<OptionDriver*>(GetPropW(owner,L"OptionDriver"));
        if(!self || self->seen)return;
        auto check=OptionsDriver::require;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(GetDlgItem(h,self->option)))return;
        self->seen=true;
        send(h,self->option,BM_CLICK);
        check(IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE,__LINE__);
        send(h,IDOK,BM_CLICK);
    }
    void run(HWND owner,int page) {
        auto check=OptionsDriver::require;
        check(SetPropW(owner,L"OptionDriver",this) && SetTimer(owner,287,35,tick),__LINE__);
        int account=-1;
        auto result=openPreferences(owner,account,page);
        KillTimer(owner,287);RemovePropW(owner,L"OptionDriver");
        check(seen && result==IDOK && preferences==prefs::Settings::read(settingsFolder()),__LINE__);
    }
};
