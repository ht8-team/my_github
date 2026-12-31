struct ManagedDriver {
    enum Mode {Cancel,Invalid,Stale,Apply} mode;
    bool done=false;
    ULONGLONG until=GetTickCount64()+16000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Account repositories failed at "<<line<<std::endl;std::exit(498);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR timer,DWORD) {
        auto driver=reinterpret_cast<ManagedDriver*>(GetPropW(owner,L"ManagedDriver"));
        if(!driver)return;
        check(GetTickCount64()<driver->until,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || !IsWindowVisible(h) || !GetDlgItem(h,MANAGED_SOURCE))return;
        KillTimer(owner,timer);
        auto f=reinterpret_cast<AccountRepositories*>(GetWindowLongPtrW(h,DWLP_USER));
        check(f && f->ready && f->target.id=="102" && f->source==0 && f->visible.size()==2 &&
            !IsWindowEnabled(GetDlgItem(h,IDOK)) && send(h,MANAGED_SOURCE,CB_GETCOUNT)==3,__LINE__);
        DWORD_PTR padding{};
        check(GetWindowSubclass(GetDlgItem(h,QUERY),fieldFocus,1,&padding) && !IsWindowVisible(GetDlgItem(h,MANAGED_REVIEW)),__LINE__);
        auto action=[&] {
            send(h,IDOK,BM_CLICK);
            check(f->task.valid() && f->task.wait_for(4s)==std::future_status::ready,__LINE__);
            SendMessageW(h,WM_TIMER,17,0);
        };
        auto use=[&](int index) {
            send(h,MANAGED_SOURCE,CB_SETCURSEL,index);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(MANAGED_SOURCE,CBN_SELCHANGE),LPARAM(GetDlgItem(h,MANAGED_SOURCE)));
        };
        use(2);
        check(f->model.from=="101" && f->visible.size()==5 && send(h,ITEMS,LB_GETSELCOUNT)==2,__LINE__);
        set(h,QUERY,L"not-here");
        check(IsWindowVisible(GetDlgItem(h,OPT_EMPTY)) && !IsWindowEnabled(GetDlgItem(h,MANAGED_ALL)),__LINE__);
        set(h,QUERY,L"已移动");
        check(f->visible.size()==1,__LINE__);
        send(h,MANAGED_ALL,BM_CLICK);
        if(driver->mode==Invalid) {
            action();
            check(f->review.is_null() && text(h,INFO).find(L"无法核对")!=std::wstring::npos,__LINE__);
            driver->done=true;send(h,IDCANCEL,BM_CLICK);return;
        }
        send(h,MANAGED_BACK,BM_CLICK);
        check(!IsWindowEnabled(GetDlgItem(h,IDOK)) && IsWindowEnabled(GetDlgItem(h,MANAGED_SOURCE)),__LINE__);
        set(h,QUERY,L"OCTO-lab/desk");
        check(f->visible.size()==2,__LINE__);
        send(h,MANAGED_ALL,BM_CLICK);
        set(h,QUERY,L"old-checkout");send(h,MANAGED_NONE,BM_CLICK);
        check(f->model.additions().size()==2 && !IsWindowEnabled(GetDlgItem(h,MANAGED_SOURCE)),__LINE__);
        send(h,MANAGED_CLEAR,BM_CLICK);
        check(send(h,ITEMS,LB_GETSELCOUNT)==3 && text(h,MANAGED_TOTAL).find(L"移除 1")!=std::wstring::npos,__LINE__);
        if(driver->mode==Cancel)check(snapshot(h,L"account-repositories"),__LINE__);
        set(h,QUERY,L"preview-desktop");
        check(f->visible.size()==1,__LINE__);
        action();
        check(f->review.is_object() && f->review.size()==2 && f->visible.size()==3 &&
            !IsWindowVisible(GetDlgItem(h,QUERY)) && text(h,IDOK)==L"保存更改" &&
            IsWindowVisible(GetDlgItem(h,MANAGED_REVIEW)) && text(h,MANAGED_REVIEW).find(L"@lin-demo")!=std::wstring::npos &&
            text(h,MANAGED_TOTAL).starts_with(L"共 3 项更改"),__LINE__);
        if(driver->mode==Cancel) {
            check(snapshot(h,L"account-repositories-review"),__LINE__);
            send(h,MANAGED_BACK,BM_CLICK);
            check(f->visible.size()==1 && text(h,QUERY)==L"preview-desktop" && f->model.additions().size()==2,__LINE__);
            driver->done=true;send(h,IDCANCEL,BM_CLICK);return;
        }
        if(driver->mode==Stale) {
            repositories::Library::update(recentFolder(),"102",[](auto& list){list.aliases[list.paths.front()]="另一个窗口";});
            action();
            check(!f->ready && !IsWindowEnabled(GetDlgItem(h,IDOK)) && text(h,INFO).find(L"未保存")!=std::wstring::npos,__LINE__);
            send(h,MANAGED_BACK,BM_CLICK);
            check(f->ready && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            driver->done=true;send(h,IDCANCEL,BM_CLICK);return;
        }
        driver->done=true;action();
        check(!f->outcome.empty(),__LINE__);
    }
};
void accountRepositoriesWindows(HWND owner) {
    using Library=repositories::Library;
    using Driver=ManagedDriver;
    auto check=Driver::check;
    auto oldFolder=fixtureSettings;
    fixtureSettings/=L"account-repositories";
    auto saved=repoLibrary;
    auto original=accounts;
    auto path=[](const char* name){return utfPath(std::filesystem::absolute(name));};
    auto sample=path("sample-desktop"),preview=path("preview-desktop"),shared=path("clean-desktop");
    auto previous=path("old-checkout"),missing=path("missing-checkout");
    auto source=Library::update(recentFolder(),"101",[&](auto& list) {
        list.remember(sample,{{"repo","octo-lab/desktop"}});
        list.aliases[sample]="桌面客户端";
        list.remember(preview,{{"repo","octo-lab/desktop"}});
        list.remember(missing,Json::object());list.aliases[missing]="已移动";
        list.remember(shared,Json::object());
        auto checkout=mygh::local(sample,{{"op","registrationCandidate"}}).at("checkout");
        list.setAutomatic(sample,"octo-lab/desktop",checkout,true);
        list.setPushAfterCommit(sample,"octo-lab/desktop",checkout,true);
    });
    repoLibrary=source;
    auto before=Library::update(recentFolder(),"102",[&](auto& list) {
        list.remember(shared,Json::object());list.aliases[shared]="发布工作区";
        list.remember(previous,Json::object());
    });
    Directory directory;
    auto h=CreateDialogParamW(app,MAKEINTRESOURCEW(DIRECTORY_DIALOG),owner,directoryProc,LPARAM(&directory));
    check(h && selected==0,__LINE__);
    ShowWindow(h,SW_SHOW);set(h,QUERY,L"cloud");
    check(directory.visible==std::vector<int>{1} && IsWindowVisible(GetDlgItem(h,ACCOUNT_REPOS)),__LINE__);
    for(auto mode:{Driver::Cancel,Driver::Invalid,Driver::Stale,Driver::Apply}) {
        Driver driver{mode};
        check(SetPropW(h,L"ManagedDriver",&driver) && SetTimer(h,246,40,Driver::tick),__LINE__);
        send(h,ACCOUNT_REPOS,BM_CLICK);RemovePropW(h,L"ManagedDriver");
        auto target=Library::read(recentFolder(),"102");
        check(driver.done && accounts==original && selected==0 && repoLibrary==source &&
            Library::read(recentFolder(),"101")==source && text(h,QUERY)==L"cloud",__LINE__);
        if(mode==Driver::Stale)before.aliases[shared]="另一个窗口";
        if(mode!=Driver::Apply)check(target==before,__LINE__);
        else check(target.paths.size()==3 && target.contains(sample) && target.contains(preview) &&
            !target.contains(previous) && target.recent==std::vector<std::string>{shared} &&
            target.aliases==before.aliases && target.origins.at(sample)=="octo-lab/desktop" &&
            target.fetchCheckouts.empty() && target.pushCheckouts.empty() && text(h,INFO).find(L"@cloud-demo")!=std::wstring::npos,__LINE__);
    }
    DestroyWindow(h);
    fixtureSettings=oldFolder;repoLibrary=std::move(saved);
    std::cout<<"PASS account repository management: source isolation, filter selection, review, stale storage and DPAPI save"<<std::endl;
}
