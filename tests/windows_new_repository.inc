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
            require(!ready && form->account==1 && selected==1 && text(h,REPO_PROFILE)==L"@cloud-demo" &&
                IsDlgButtonChecked(h,REPO_COMMIT)==BST_CHECKED && !IsWindowEnabled(GetDlgItem(h,SIGN_ENABLED)),__LINE__);
            require(!IsWindowEnabled(GetDlgItem(h,REPO_USE_ACCOUNT)) && !form->openAsProfile,__LINE__);
            set(h,AUTHOR_EMAIL,L"draft@example.invalid");
            form->selectProfile(h,0);
            require(text(h,AUTHOR_NAME)==L"Lin Chen" && text(h,AUTHOR_EMAIL)==L"lin@example.invalid" &&
                form->branch=="team/develop" && form->checked(h,SIGN_ENABLED) &&
                text(h,SIGN_STATUS)==wide(mygh::sshsig::fingerprint(form->publicKey)),__LINE__);
            send(h,REPO_USE_ACCOUNT,BM_CLICK);
            require(form->openAsProfile && text(h,REPO_ACCOUNT_NOTE).find(L"SOCKS5")!=std::wstring::npos,__LINE__);
            send(h,SIGN_ENABLED,BM_CLICK);
            form->selectProfile(h,1);
            require(!form->openAsProfile && !form->checked(h,REPO_USE_ACCOUNT),__LINE__);
            require(text(h,AUTHOR_EMAIL)==L"draft@example.invalid" && form->branch=="main" && form->publicKey.empty(),__LINE__);
            form->selectProfile(h,0);
            require(!form->checked(h,SIGN_ENABLED) && IsWindowEnabled(GetDlgItem(h,SIGN_ENABLED)),__LINE__);
            send(h,SIGN_ENABLED,BM_CLICK);
            set(h,CLONE_TARGET,driver->parent.wstring());
            set(h,REPO_NAME,L"existing");
            ++step;
        } else if(step==1) {
            require(!ready && text(h,REPO_LOCATION).find(L"已存在")!=std::wstring::npos &&
                snapshot(h,L"new-repo-existing"),__LINE__);
            require(IsWindowVisible(GetDlgItem(h,REPO_ALTERNATIVE)) && text(h,REPO_NAME)==L"existing",__LINE__);
            send(h,REPO_ALTERNATIVE,BM_CLICK);
            require(!IsWindowVisible(GetDlgItem(h,REPO_ALTERNATIVE)) && text(h,REPO_NAME)==L"existing-2" &&
                !std::filesystem::exists(driver->parent/L"existing-2") && form->pending,__LINE__);
            send(h,REPO_COMMIT,BM_CLICK);
            require(!IsWindowEnabled(GetDlgItem(h,AUTHOR_EMAIL)) && !form->checked(h,SIGN_ENABLED) &&
                !IsWindowEnabled(GetDlgItem(h,SIGN_ENABLED)),__LINE__);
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
            send(h,REPO_COMMIT,BM_CLICK);
            require(form->checked(h,SIGN_ENABLED),__LINE__);
            set(h,AUTHOR_EMAIL,L"invalid");
            require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            ++step;
        } else if(step==3) {
            require(!ready && text(h,REPO_LOCATION).find(L"邮箱")!=std::wstring::npos,__LINE__);
            set(h,CLONE_TARGET,driver->parent.wstring());set(h,REPO_NAME,L"taken");
            set(h,AUTHOR_EMAIL,L"notes@example.invalid");
            ++step;
        } else if(step==4) {
            require(ready && std::filesystem::create_directory(driver->parent/L"taken") &&
                !form->request.contains("signingKey") && form->request.at("initialBranch")=="team/develop",__LINE__);
            ++step;send(h,IDOK,BM_CLICK);
        } else if(step==5) {
            require(!ready && form->error && !form->writing && std::filesystem::is_empty(driver->parent/L"taken") &&
                text(h,REPO_LOCATION).find(L"已存在")!=std::wstring::npos,__LINE__);
            set(h,REPO_NAME,L"desktop-notes");++step;
        } else if(step==6) {
            require(!form->openAsProfile && text(h,REPO_ACCOUNT_NOTE).find(L"@cloud-demo")!=std::wstring::npos,__LINE__);
            if(dark)send(h,REPO_USE_ACCOUNT,BM_CLICK);
            require(form->openAsProfile==dark,__LINE__);
            require(ready && text(h,REPO_GUIDE).find(L"嵌套仓库")!=std::wstring::npos &&
                text(h,REPO_LOCATION)==(driver->parent/L"desktop-notes").wstring() &&
                text(h,INFO).find(L"4 个文件")!=std::wstring::npos && text(h,INFO).find(L"签名")!=std::wstring::npos &&
                selected==1 && form->owner=="101" && snapshot(h,L"new-repo"),__LINE__);
            ++step;send(h,IDOK,BM_CLICK);
            require(form->writing && !IsWindowEnabled(GetDlgItem(h,IDOK)) && !IsWindowEnabled(GetDlgItem(h,IDCANCEL)),__LINE__);
        } else require(false,__LINE__);
    }
};
int newRepositoryWindows(HWND h) {
    CreateRepositoryDriver driver;
    prefs::GitSettings profile{"team/develop","Lin Chen","lin@example.invalid",true,signing::create("101")};
    preferences.update("101",profile);
    std::ofstream(driver.parent/"allowed",std::ios::binary)<<"notes@example.invalid "<<profile.key.publicKey<<"\n";
    // A mandatory key cannot be unchecked or substituted by the active account.
    auto priorLocations=repoLibrary.locations;
    repoLibrary.locations={utfPath(driver.parent)};
    NewRepositoryForm required;
    required.defaults={{"signingPolicy",{{"required",true},{"expected",profile.key.publicKey}}}};
    auto dlg=CreateDialogParamW(app,MAKEINTRESOURCEW(CREATE_REPO_DIALOG),h,newRepositoryProc,(LPARAM)&required);
    auto require=CreateRepositoryDriver::require;
    require(dlg && !IsWindowEnabled(GetDlgItem(dlg,REPO_COMMIT)) && !required.checked(dlg,REPO_COMMIT) &&
        text(dlg,SIGN_STATUS).find(L"要求 SSH")!=std::wstring::npos,__LINE__);
    required.selectProfile(dlg,0);
    require(text(dlg,CLONE_TARGET)==driver.parent.wstring() && !required.manualPath,__LINE__);
    send(dlg,REPO_USE_ACCOUNT,BM_CLICK);
    require(required.locations.owner==0 && text(dlg,CLONE_TARGET)!=driver.parent.wstring(),__LINE__);
    send(dlg,REPO_USE_ACCOUNT,BM_CLICK);
    require(text(dlg,CLONE_TARGET)==driver.parent.wstring(),__LINE__);
    require(required.checked(dlg,REPO_COMMIT) && required.checked(dlg,SIGN_ENABLED) &&
        !IsWindowEnabled(GetDlgItem(dlg,SIGN_ENABLED)) && snapshot(dlg,L"new-repo-required"),__LINE__);
    required.defaults["signingPolicy"]["expected"]="mismatch";
    required.selectProfile(dlg,0);
    require(!IsWindowEnabled(GetDlgItem(dlg,REPO_COMMIT)) && !required.checked(dlg,SIGN_ENABLED) &&
        text(dlg,SIGN_STATUS).find(L"不同")!=std::wstring::npos,__LINE__);
    DestroyWindow(dlg);
    repoLibrary.locations=std::move(priorLocations);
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
       selected!=(dark?0:1) || desktop.version.value("branch","")!="team/develop" || desktop.version.value("head","").empty() ||
       repoLibrary.locations!=std::vector<std::string>{utfPath(driver.parent)} ||
       repoLibrary.recent.size()!=1 || repoLibrary.recent.front()!=utfPath(driver.parent/L"desktop-notes"))return 244;
    if(dark)require(vault::initialAccount(accounts,sessionFolder())==0 && desktop.email=="lin@example.invalid" &&
        repositories::Library::read(recentFolder(),"101")==repoLibrary &&
        repositories::Library::read(recentFolder(),"102").paths.empty(),__LINE__);
    std::cout<<"PASS new repository profile selection, draft isolation and initial SSH signature"<<std::endl;
    return 0;
}

// Follow the toolbar into the real publish dialog. No online account or
// write request is used by the native window fixture.
struct PublishDriver {
    bool inspected=false;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<PublishDriver*>(GetPropW(owner,L"PublishDriver"));
        if(!self || self->inspected)return;
        auto require=CreateRepositoryDriver::require;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,PUBLISH_ACCOUNT))return;
        auto form=reinterpret_cast<Publication*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form)return;
        self->inspected=true;
        auto& q=form->job.query;
        if(selected<0) {
            require(form->account<0 && form->job.account.empty() && !form->owners.valid() &&
                !q.contains("confirmedId") && form->orgs.empty() && !IsWindowEnabled(GetDlgItem(h,IDOK)) &&
                !IsWindowEnabled(GetDlgItem(h,PUBLISH_ORG)) && snapshot(h,L"publish-choose-account"),__LINE__);
            form->selectProfile(h,0);
            require(q.at("confirmedId")=="101" && q.at("repo")=="lin-demo/desktop-notes" && form->privateRepo(h),__LINE__);
            send(h,IDCANCEL,BM_CLICK);return;
        }
        if(!selected) {
            require(form->account==0 && form->privateRepo(h) && q.at("repo")=="lin-demo/desktop-notes" &&
                q.at("confirmedId")=="101" && text(h,PUBLISH_ACCOUNT).find(L"SOCKS5")!=std::wstring::npos &&
                snapshot(h,L"publish-switched"),__LINE__);
            send(h,IDCANCEL,BM_CLICK);return;
        }
        require(form->account==1 && form->privateRepo(h) && q.at("repo")=="cloud-demo/desktop-notes" &&
            q.at("personal") && !q.contains("confirmed") && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        set(h,REPO_DESCRIPTION,L"在桌面上整理项目笔记。");
        require(snapshot(h,L"publish-repo"),__LINE__);
        set(h,REPO_NAME,L"");
        require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        set(h,REPO_NAME,L"demo.git");
        require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        set(h,REPO_NAME,L"desktop notes");
        form->org=0;form->preview(h);
        send(h,PUBLISH_PRIVATE,BM_CLICK);
        require(q.at("repo")=="cloud-team/desktop-notes" && !q.at("private") && !q.at("personal") &&
            form->summary().find(L"公开仓库")!=std::wstring::npos && snapshot(h,L"publish-public"),__LINE__);
        form->selectProfile(h,0);
        require(q.at("repo")=="lin-demo/desktop-notes" && q.at("private") && q.at("personal") &&
            q.at("ownerId")=="101" && q.at("confirmedId")=="101" && form->org==-1 &&
            text(h,PUBLISH_ACCOUNT).find(L"SOCKS5")!=std::wstring::npos,__LINE__);
        form->org=0;set(h,REPO_NAME,L"desktop-notes");form->preview(h);
        require(q.at("repo")=="octo-lab/desktop-notes" && q.at("ownerId")=="819" &&
            q.at("description")=="在桌面上整理项目笔记。" && selected==1 && snapshot(h,L"publish-org"),__LINE__);
        send(h,IDCANCEL,BM_CLICK);
    }
};
int publishWindows(HWND h) {
    PublishDriver driver;
    int original=selected;
    if(desktop.syncAction()!=PUBLISH_REPO || text(h,RELOAD)!=L"发布仓库" ||
       localView.suggestions.empty() || localView.suggestions.front().command!=PUBLISH_REPO ||
       (selected==1 && !snapshot(h,L"publish-worktree")))return 245;
    if(!SetPropW(h,L"PublishDriver",&driver) || !SetTimer(h,98,50,PublishDriver::tick))return 246;
    send(h,RELOAD,BM_CLICK);
    KillTimer(h,98);RemovePropW(h,L"PublishDriver");
    if(!driver.inspected || selected!=original || desktop.task.valid() || desktop.syncAction()!=PUBLISH_REPO)return 247;
    return 0;
}
