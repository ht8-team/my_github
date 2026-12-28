// Drive the actual Ctrl+N path and asynchronous form. The only writable
// destination is a disposable Actions fixture, checked independently by Git.
struct CreateRepositoryDriver {
    int step=0;
    ULONGLONG deadline=GetTickCount64()+16000;
    std::filesystem::path parent=std::filesystem::absolute(dark?L"projects-dark":L"projects-light");
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Create repository check failed at "<<line<<std::endl;std::exit(239);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<CreateRepositoryDriver*>(GetPropW(owner,L"CreateRepositoryDriver"));
        if(!driver)return;
        require(GetTickCount64()<driver->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,REPO_NAME))return;
        auto form=reinterpret_cast<NewRepositoryForm*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->task.valid() || form->pending)return;
        auto& step=driver->step;
        bool ready=IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE;
        if(!step) {
            require(!ready && IsDlgButtonChecked(h,REPO_COMMIT)==BST_CHECKED,__LINE__);
            set(h,CLONE_TARGET,driver->parent.wstring());
            set(h,REPO_NAME,L"existing");
            ++step;
        } else if(step==1) {
            require(!ready && text(h,REPO_LOCATION).find(L"已存在")!=std::wstring::npos &&
                snapshot(h,L"new-repo-existing"),__LINE__);
            send(h,REPO_COMMIT,BM_CLICK);
            require(!IsWindowEnabled(GetDlgItem(h,AUTHOR_EMAIL)),__LINE__);
            set(h,REPO_NAME,L"temporary");
            set(h,REPO_NAME,L"desktop-notes");
            set(h,CLONE_TARGET,std::filesystem::temp_directory_path().wstring());
            set(h,REPO_DESCRIPTION,L"在桌面上整理项目笔记。");
            send(h,REPO_README,BM_CLICK);
            form->ignore=1;form->license=1;form->presets(h);form->changed(h);
            ++step;
        } else if(step==2) {
            require(ready && !form->nested && !std::filesystem::exists(driver->parent/L"desktop-notes") &&
                IsWindowEnabled(GetDlgItem(h,AUTHOR_NAME)) && text(h,REPO_LICENSE)==L"MIT" &&
                text(h,REPO_IGNORE)==L"C++" && snapshot(h,L"new-repo-uncommitted"),__LINE__);
            send(h,REPO_COMMIT,BM_CLICK);set(h,AUTHOR_EMAIL,L"invalid");
            require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            ++step;
        } else if(step==3) {
            require(!ready && text(h,REPO_LOCATION).find(L"邮箱")!=std::wstring::npos,__LINE__);
            set(h,CLONE_TARGET,driver->parent.wstring());set(h,REPO_NAME,L"taken");
            set(h,AUTHOR_EMAIL,L"notes@example.invalid");
            ++step;
        } else if(step==4) {
            require(ready && std::filesystem::create_directory(driver->parent/L"taken"),__LINE__);
            ++step;send(h,IDOK,BM_CLICK);
        } else if(step==5) {
            require(!ready && form->error && !form->writing && std::filesystem::is_empty(driver->parent/L"taken") &&
                text(h,REPO_LOCATION).find(L"已存在")!=std::wstring::npos,__LINE__);
            set(h,REPO_NAME,L"desktop-notes");++step;
        } else if(step==6) {
            require(ready && text(h,REPO_GUIDE).find(L"嵌套仓库")!=std::wstring::npos &&
                text(h,REPO_LOCATION)==(driver->parent/L"desktop-notes").wstring() &&
                text(h,INFO).find(L"4 个文件")!=std::wstring::npos && snapshot(h,L"new-repo"),__LINE__);
            ++step;send(h,IDOK,BM_CLICK);
            require(form->writing && !IsWindowEnabled(GetDlgItem(h,IDOK)) && !IsWindowEnabled(GetDlgItem(h,IDCANCEL)),__LINE__);
        } else require(false,__LINE__);
    }
};
int newRepositoryWindows(HWND h) {
    CreateRepositoryDriver driver;
    BYTE saved[256]{},keys[256]{};
    keys[VK_CONTROL]=0x80;
    if(!GetKeyboardState(saved) || !SetKeyboardState(keys))return 240;
    send(h,ACCOUNTS,WM_KEYDOWN,'N');
    if(!SetKeyboardState(saved))return 241;
    MSG message{};
    if(!PeekMessageW(&message,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) || message.wParam!=CREATE_REPO)return 242;
    if(!SetPropW(h,L"CreateRepositoryDriver",&driver) || !SetTimer(h,97,40,CreateRepositoryDriver::tick))return 243;
    DispatchMessageW(&message);
    KillTimer(h,97);RemovePropW(h,L"CreateRepositoryDriver");
    for(int i=0;i<500 && desktop.task.valid();++i){pumpFixturePaint();Sleep(10);desktop.poll(h);}
    if(driver.step!=7 || desktop.task.valid() || !localMode || localLog || !rows.empty() ||
       desktop.version.value("branch","")!="main" || desktop.version.value("head","").empty() ||
       recentPaths.size()!=1 || recentPaths.front()!=utfPath(driver.parent/L"desktop-notes"))return 244;
    return 0;
}
