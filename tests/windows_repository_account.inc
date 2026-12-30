// Real native dialogs and DPAPI in the disposable options directory. No HTTP
// calls are needed to choose a profile, load its drafts or inspect publishing.
struct RepositoryAccountDriver {
    int target;
    bool cancel=false,seen=false,avatar=false,preset=false;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<RepositoryAccountDriver*>(GetPropW(owner,L"RepositoryAccountDriver"));
        if(!self || self->seen)return;
        auto require=CreateRepositoryDriver::require;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(GetDlgItem(h,COMMIT_GIT_OPTIONS)) {
            require(!self->avatar && IsWindowEnabled(GetDlgItem(h,REPO_ACCOUNT)),__LINE__);
            self->avatar=true;send(h,REPO_ACCOUNT,BM_CLICK);return;
        }
        if(!GetDlgItem(h,REPO_ACCOUNT_ROUTE))return;
        self->seen=true;
        auto picker=reinterpret_cast<RepositoryAccountPicker*>(GetWindowLongPtrW(h,DWLP_USER));
        require(picker && picker->choice==(self->preset?self->target:selected) &&
            bool(IsWindowEnabled(GetDlgItem(h,IDOK)))==self->preset && send(h,ITEMS,LB_GETCOUNT)==3,__LINE__);
        RECT list{};GetClientRect(GetDlgItem(h,ITEMS),&list);
        require(list.bottom==3*send(h,ITEMS,LB_GETITEMHEIGHT),__LINE__);
        if(self->preset) {
            require(picker->owner==profileId(self->target) && text(h,QUERY).empty() &&
                text(h,REPO_ACCOUNT_ROUTE).find(profileTitle(self->target))!=std::wstring::npos &&
                snapshot(h,self->target<0?L"repo-account-menu-local":L"repo-account-menu"),__LINE__);
            send(h,self->cancel?IDCANCEL:IDOK,BM_CLICK);return;
        }
        if(self->cancel) {
            require(snapshot(h,L"repo-account"),__LINE__);
            RECT before{},after{};GetWindowRect(GetDlgItem(h,IDOK),&before);
            set(h,QUERY,L"no-match");
            GetWindowRect(GetDlgItem(h,IDOK),&after);
            require(EqualRect(&before,&after),__LINE__);
            require(!IsWindowEnabled(GetDlgItem(h,IDOK)) && IsWindowVisible(GetDlgItem(h,REPO_ACCOUNT_EMPTY)) &&
                text(h,SIGN_STATUS).empty() && text(h,IDENTITY_PREVIEW).empty(),__LINE__);
            set(h,QUERY,L"研发");
            require(picker->choice==0 && send(h,ITEMS,LB_GETCOUNT)==1,__LINE__);
            set(h,QUERY,L"SOCKS5");
            require(picker->choice==0 && send(h,ITEMS,LB_GETCOUNT)==1,__LINE__);
        }
        set(h,QUERY,self->target<0?L"本地档案":self->target?L"CLOUD-demo":L"LIN@EXAMPLE.INVALID");
        require(picker->choice==self->target && IsWindowEnabled(GetDlgItem(h,IDOK)) &&
            send(h,ITEMS,LB_GETCOUNT)==1,__LINE__);
        if(self->target==0)require(text(h,IDENTITY_PREVIEW).find(L"lin@example.invalid")!=std::wstring::npos &&
            text(h,SIGN_STATUS).find(L"SHA256:")!=std::wstring::npos &&
            text(h,REPO_ACCOUNT_ROUTE).find(L"SOCKS5")!=std::wstring::npos && snapshot(h,L"repo-account-profile"),__LINE__);
        if(self->target<0)require(text(h,REPO_ACCOUNT_ROUTE).find(L"未选择登录")!=std::wstring::npos,__LINE__);
        send(h,self->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
template<class Settle>
bool repositoryAccountWindows(HWND h,Settle settle) {
    auto check=CreateRepositoryDriver::require;
    auto folder=desktop.path;
    auto version=desktop.version;
    auto count=jobs.size();
    auto menu=menuEntries(h,MENU_REPO);
    check(std::any_of(menu.begin(),menu.end(),[](auto& item){return item.command==REPO_ACCOUNT && item.enabled;}),__LINE__);
    checkRepositoryProfiles(h);
    auto choose=[&](int target,bool cancel=false,bool preset=false) {
        auto before=selected;
        RepositoryAccountDriver driver{target,cancel};driver.preset=preset;
        check(SetPropW(h,L"RepositoryAccountDriver",&driver) && SetTimer(h,88,40,RepositoryAccountDriver::tick),__LINE__);
        if(preset)switchRepositoryAccount(h,folder,profileFromMenu(folder,target,true));
        else if(cancel)send(h,COMMIT_IDENTITY,BM_CLICK);
        else if(target==0) {
            BYTE saved[256]{},keys[256]{};
            keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
            check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
            send(h,ACCOUNTS,WM_KEYDOWN,'K');
            check(SetKeyboardState(saved)!=FALSE,__LINE__);
            MSG message{};
            check(PeekMessageW(&message,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && message.wParam==REPO_ACCOUNT,__LINE__);
            DispatchMessageW(&message);
        } else menuCommand(h,REPO_ACCOUNT);
        KillTimer(h,88);RemovePropW(h,L"RepositoryAccountDriver");
        check(driver.seen && driver.avatar==(cancel && !preset) && settle() && desktop.path==folder &&
            desktop.version==version && jobs.size()==count && selected==(cancel?before:target) && localMode,__LINE__);
        if(!cancel)check(vault::initialAccount(accounts,sessionFolder())==target &&
            repositories::Library::read(recentFolder(),profileId(target))==repoLibrary &&
            repoLibrary.recent.front()==folder,__LINE__);
    };
    auto original=selected;
    set(h,LOCAL_SUMMARY,L"保留原草稿");
    choose(1-original,true);
    choose(1-original,true,true);
    check(text(h,LOCAL_SUMMARY)==L"保留原草稿",__LINE__);
    // Re-reading a stale Git identity must not register the directory or
    // switch the workspace. Simulate a stale preview without editing Git.
    auto email=desktop.gitEmail;
    desktop.gitEmail="stale@example.invalid";
    desktop.openAs(h,folder,1-original);
    desktop.gitEmail=email;
    check(settle() && selected==original && text(h,STATUS).find(L"已变化")!=std::wstring::npos &&
        text(h,LOCAL_SUMMARY)==L"保留原草稿",__LINE__);
    auto to=profileId(1-original);
    std::filesystem::create_directories(recentFolder());
    auto lock=recentFolder()/wide(to+".dpapi.lock");
    auto held=CreateFileW(lock.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    check(held!=INVALID_HANDLE_VALUE,__LINE__);
    desktop.openAs(h,folder,1-original);
    check(settle() && selected==original && text(h,STATUS).find(L"保留当前账号")!=std::wstring::npos &&
        repositories::Library::read(recentFolder(),to).paths.empty(),__LINE__);
    CloseHandle(held);
    repositories::Library::update(recentFolder(),"101",[&](auto& list){
        list.remember(folder,Json::object());list.aliases[folder]="个人笔记";
    });
    choose(1-original);
    check(text(h,LOCAL_SUMMARY).empty(),__LINE__);
    set(h,LOCAL_SUMMARY,L"另一份草稿");
    choose(original);
    check(text(h,LOCAL_SUMMARY)==L"保留原草稿",__LINE__);
    if(selected!=0)choose(0);
    check(desktop.email=="lin@example.invalid" && gitSettings().sign && text(h,REPOSITORY)==L"个人笔记" &&
        text(h,ACCOUNTS)==L"@lin-demo" && !publishWindows(h),__LINE__);
    choose(-1,false,true);
    check(text(h,LOCAL_SUMMARY).empty() && gitSettings().key.empty() && !repoLibrary.aliases.contains(folder) &&
        !publishWindows(h),__LINE__);
    choose(1,false,true);
    check(text(h,LOCAL_SUMMARY)==(original==1?L"保留原草稿":L"另一份草稿") && !repoLibrary.aliases.contains(folder) &&
        text(h,REPOSITORY)==L"desktop-notes" && text(h,ACCOUNTS)==L"@cloud-demo" && gitSettings().key.empty(),__LINE__);
    preferences.update("101",{});
    std::cout<<"PASS repository account reopen, search, stale identity, DPAPI lock, isolated drafts and publish route"<<std::endl;
    return true;
}
