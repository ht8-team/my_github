// Exercise the actual clone dialog with local fixtures. Only the separate
// --public-clone job downloads data, using the anonymous GitHub transport.
struct CloneDriver {
    ULONGLONG deadline=GetTickCount64()+12000;
    bool done=false;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Clone dialog check failed at "<<line<<std::endl;std::exit(252);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CloneDriver*>(GetPropW(owner,L"CloneDriver"));
        if(!self || self->done)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,CLONE_URL))return;
        auto form=reinterpret_cast<CloneForm*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form)return;
        self->done=true;
        require(form->url && form->repository=="ht8-team/my_github" && form->profile==0 &&
            text(h,CLONE_ACCOUNT).find(L"SOCKS5")!=std::wstring::npos,__LINE__);
        send(h,CLONE_GITHUB,BM_CLICK);
        require(!form->url && form->catalog.valid(),__LINE__);
        form->selectProfile(h,1);
        require(form->profile==1 && selected==0 && form->job.account.at("id")=="102",__LINE__);
        send(h,IDCANCEL,BM_CLICK);
    }
};
bool waitForClonePath(HWND h,CloneForm& form) {
    for(int i=0;i<500 && (form.due || form.checking.valid());++i){form.pollPath(h);Sleep(5);}
    return !form.due && !form.checking.valid() && form.valid && IsWindowEnabled(GetDlgItem(h,IDOK));
}
void cloneWindows(HWND owner) {
    auto require=CloneDriver::require;
    auto parent=std::filesystem::absolute(L"sample-desktop");
    auto folder=parent/L"my_github";
    GitJob job;job.account=accounts[0];job.query={{"op","clone"},{"repo","ht8-team/my_github"}};
    auto priorLocations=repoLibrary.locations;
    repoLibrary.locations={utfPath(parent)};
    CloneForm form{job};
    auto h=CreateDialogParamW(app,MAKEINTRESOURCEW(CLONE_DIALOG),owner,cloneProc,(LPARAM)&form);
    require(h && form.url && !form.catalog.valid() && text(h,CLONE_TARGET).ends_with(L"my_github"),__LINE__);
    require(text(h,CLONE_TARGET)==folder.wstring() && form.locations.recent==repoLibrary.locations &&
        text(h,CLONE_FOLDER_NAME).ends_with(L"my_github"),__LINE__);
    require(waitForClonePath(h,form) && job.path==utfPath(folder) && snapshot(h,L"clone"),__LINE__);
    for(auto invalid:{L"https://github.com.invalid/owner/repo",L"owner/repo.git.git",L"git@github.com:owner/repo"}) {
        set(h,CLONE_SOURCE,invalid);
        require(!IsWindowEnabled(GetDlgItem(h,IDOK)) && job.path.empty() && !job.query.contains("repo"),__LINE__);
    }
    set(h,CLONE_SOURCE,L"https://github.com/ht8-team/my_github.git");
    set(h,CLONE_TARGET,(parent/L"src").wstring());
    require(!waitForClonePath(h,form) && text(h,INFO).find(L"已存在")!=std::wstring::npos && snapshot(h,L"clone-existing"),__LINE__);
    require(IsWindowVisible(GetDlgItem(h,REPO_ALTERNATIVE)) && text(h,REPO_ALTERNATIVE)==L"改用 src-2" &&
        text(h,CLONE_TARGET)==(parent/L"src").wstring(),__LINE__);
    send(h,REPO_ALTERNATIVE,BM_CLICK);
    auto suggested=parent/L"src-2";
    require(!IsWindowVisible(GetDlgItem(h,REPO_ALTERNATIVE)) && waitForClonePath(h,form) &&
        job.path==utfPath(suggested) && text(h,CLONE_FOLDER_NAME).ends_with(L"src-2") && !std::filesystem::exists(suggested),__LINE__);
    SendMessageW(h,WM_ACTIVATE,WA_INACTIVE,0);
    require(std::filesystem::create_directory(suggested),__LINE__);
    SendMessageW(h,WM_ACTIVATE,WA_ACTIVE,0);
    require(!waitForClonePath(h,form) && job.path.empty() && !form.suggestion.target.empty(),__LINE__);
    require(std::filesystem::remove(suggested),__LINE__);
    set(h,CLONE_TARGET,(parent/L"NUL").wstring());
    require(!waitForClonePath(h,form) && form.suggestion.target.empty(),__LINE__);
    set(h,CLONE_TARGET,folder.wstring());
    form.due=1;form.pollPath(h);
    set(h,CLONE_TARGET,(parent/L"src").wstring());
    require(!waitForClonePath(h,form) && job.path.empty(),__LINE__);
    set(h,CLONE_TARGET,folder.wstring());
    send(h,CLONE_GITHUB,BM_CLICK);
    require(!form.url && form.requested==1 && form.catalog.valid() && !form.valid,__LINE__);
    auto answer=[&](Json items,bool more) {
        auto result=mygh::render({{"op","cloneRepositories"}},items);
        result["ok"]=true;result["more"]=more;
        form.response.set_value(std::move(result));form.poll(h);
    };
    auto repo=[](const char* name,bool priv=false,bool fork=false,bool archived=false) -> Json {
        return {{"full_name",name},{"private",priv},{"fork",fork},{"archived",archived}};
    };
    answer(Json::array({repo("octo-lab/workspace"),repo("lin-demo/notes",true),
        repo("lin-demo/desktop",false,true),repo("octo-lab/archive",false,false,true)}),true);
    require(form.visible.size()==4 && form.visible[0].heading==L"我的仓库" &&
        form.visible[0].item->name==L"lin-demo/desktop" && form.visible[2].heading==L"octo-lab" &&
        IsWindowVisible(GetDlgItem(h,CLONE_MORE)),__LINE__);
    send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(10,2));
    require(send(h,ITEMS,LB_GETCURSEL)==-1,__LINE__);
    send(h,QUERY,WM_KEYDOWN,VK_DOWN);
    require(waitForClonePath(h,form) && job.query.at("repo")=="lin-demo/desktop" &&
        job.path==utfPath(parent/L"desktop") && snapshot(h,L"clone-github"),__LINE__);
    send(h,CLONE_MORE,BM_CLICK);
    require(form.requested==2 && form.catalog.valid(),__LINE__);
    form.response.set_value({{"ok",false},{"error","连接超时，请重试"}});form.poll(h);
    require(form.page==1 && text(h,CLONE_MORE)==L"重试" && form.visible.size()==4,__LINE__);
    send(h,CLONE_MORE,BM_CLICK);
    require(form.requested==2,__LINE__);
    answer(Json::array({repo("Lin-demo/desktop"),repo("octo-lab/desktop-tools",true)}),false);
    require(form.visible.size()==5 && !form.more && waitForClonePath(h,form) &&
        job.query.at("repo")=="lin-demo/desktop",__LINE__);
    SetFocus(GetDlgItem(h,QUERY));
    set(h,QUERY,L"desk");
    require(form.visible.size()==2 && waitForClonePath(h,form) && snapshot(h,L"clone-filter"),__LINE__);
    set(h,QUERY,L"nothing-matches");
    require(!form.valid && form.visible.empty() && IsWindowVisible(GetDlgItem(h,CLONE_EMPTY)) &&
        snapshot(h,L"clone-empty"),__LINE__);
    set(h,QUERY,L"notes");
    require(waitForClonePath(h,form) && job.query.at("repo")=="lin-demo/notes",__LINE__);
    auto custom=parent/L"新的笔记";set(h,CLONE_TARGET,custom.wstring());
    send(h,CLONE_URL,BM_CLICK);
    require(form.url && text(h,CLONE_TARGET)==folder.wstring() && waitForClonePath(h,form) &&
        job.query.at("repo")=="ht8-team/my_github",__LINE__);
    send(h,CLONE_GITHUB,BM_CLICK);
    require(waitForClonePath(h,form) && job.path==utfPath(custom) && text(h,QUERY)==L"notes",__LINE__);
    send(h,CLONE_REFRESH,BM_CLICK);
    require(form.catalog.valid() && !form.valid && form.entries.empty(),__LINE__);
    auto old=std::move(form.response);
    form.selectProfile(h,1);
    require(form.job.account.at("id")=="102" && selected==0 && form.entries.empty() && text(h,QUERY).empty() &&
        text(h,CLONE_SOURCE).empty() && job.path.empty(),__LINE__);
    require(form.locations.recent.empty() && form.targets[0].parent!=parent && form.targets[1].parent!=parent &&
        form.suggestion.target.empty() && text(h,CLONE_FOLDER_NAME).empty(),__LINE__);
    old.set_value({{"ok",true},{"repositories",Json::array({{{"repo","stale/item"}}})}});
    form.poll(h);
    require(form.catalog.valid() && form.entries.empty(),__LINE__);
    form.targets[0].parent=parent;
    answer(Json::array({repo("cloud-demo/portal",true)}),false);
    set(h,QUERY,L"portal");
    require(waitForClonePath(h,form) && job.query.at("repo")=="cloud-demo/portal" &&
        text(h,INFO).find(L"cloud-demo")!=std::wstring::npos && snapshot(h,L"clone-switch"),__LINE__);
    DestroyWindow(h);
    require(selected==0 && !std::filesystem::exists(custom),__LINE__);

    GitJob guest;CloneForm anon{guest};anon.profile=-1;
    h=CreateDialogParamW(app,MAKEINTRESOURCEW(CLONE_DIALOG),owner,cloneProc,(LPARAM)&anon);
    require(h && anon.url && !anon.catalog.valid(),__LINE__);
    send(h,CLONE_GITHUB,BM_CLICK);
    require(!anon.catalog.valid() && snapshot(h,L"clone-signin") && IsWindowVisible(GetDlgItem(h,QUICK_LOGIN)),__LINE__);
    DestroyWindow(h);

    CloneDriver driver;
    BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
    require(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
    send(owner,ACCOUNTS,WM_KEYDOWN,'O');
    require(SetKeyboardState(saved)!=FALSE,__LINE__);
    MSG msg{};
    require(PeekMessageW(&msg,owner,WM_COMMAND,WM_COMMAND,PM_REMOVE) && msg.wParam==GIT_CLONE,__LINE__);
    require(SetPropW(owner,L"CloneDriver",&driver) && SetTimer(owner,95,40,CloneDriver::tick),__LINE__);
    DispatchMessageW(&msg);
    KillTimer(owner,95);RemovePropW(owner,L"CloneDriver");
    require(driver.done && selected==0 && !desktop.task.valid() && !localMode,__LINE__);

    auto visible=[&] {
        std::set<HWND> result;
        for(auto item=GetWindow(owner,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT))
            if(IsWindowVisible(item))result.insert(item);
        return result;
    };
    auto before=visible();
    auto status=text(owner,STATUS);
    auto previousHistory=history;
    SetFocus(GetDlgItem(owner,ACCOUNTS));
    GitJob preview;preview.account=accounts[1];preview.path=utfPath(custom);
    preview.query={{"op","clone"},{"repo","cloud-demo/portal"}};
    cloning.simulate=true;cloning.begin(owner,preview,1);
    auto tick=[&]{SendMessageW(owner,WM_TIMER,1,0);};
    auto& p=cloning.job->progress;
    p.objects=100;p.received=64;p.indexed=64;p.bytes=1835008;
    tick();
    require(cloning.percent==64 && text(owner,CLONE_DETAILS).find(L"接收对象")!=std::wstring::npos &&
        visible()==std::set<HWND>{GetDlgItem(owner,CLONE_DETAILS),GetDlgItem(owner,CLONE_CANCEL),
            GetDlgItem(owner,FRAME_MINIMIZE),GetDlgItem(owner,FRAME_MAXIMIZE),GetDlgItem(owner,FRAME_CLOSE)} &&
        snapshot(owner,L"clone-progress"),__LINE__);
    SendMessageW(owner,WM_COMMAND,VIEW_FULLSCREEN,0);
    require(fullScreen.active && cloning.job && !p.cancel && !IsWindowVisible(GetDlgItem(owner,FRAME_CLOSE)) &&
        IsWindowVisible(GetDlgItem(owner,CLONE_CANCEL)) && !IsWindowVisible(GetDlgItem(owner,REPOSITORY)),__LINE__);
    SendMessageW(owner,WM_COMMAND,VIEW_FULLSCREEN,0);
    require(!fullScreen.active && cloning.job && !p.cancel && GetFocus()==GetDlgItem(owner,CLONE_CANCEL),__LINE__);
    SendMessageW(owner,WM_COMMAND,WORKBENCH,0);
    require(selected==0 && history==previousHistory,__LINE__);
    p.received=100;p.indexed=80;tick();
    require(cloning.percent==80 && text(owner,CLONE_DETAILS).find(L"索引对象")!=std::wstring::npos,__LINE__);
    p.files=50;p.checkedOut=25;tick();
    require(cloning.percent==50 && text(owner,CLONE_DETAILS).find(L"检出文件")!=std::wstring::npos,__LINE__);
    cloning.response.set_value({{"ok",false},{"error","连接中断，请检查代理。"}});tick();
    require(cloning.failed() && IsWindowVisible(GetDlgItem(owner,CLONE_RETRY)) &&
        text(owner,CLONE_DETAILS)==L"连接中断，请检查代理。" && snapshot(owner,L"clone-failed"),__LINE__);
    require(SetKeyboardState(keys)!=FALSE,__LINE__);
    send(owner,CLONE_RETRY,WM_KEYDOWN,'O');
    require(SetKeyboardState(saved) && !PeekMessageW(&msg,owner,WM_COMMAND,WM_COMMAND,PM_REMOVE),__LINE__);
    require(send(owner,CLONE_RETRY,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE,__LINE__);
    send(owner,CLONE_RETRY,WM_KEYDOWN,VK_RETURN);
    require(cloning.job && cloning.job->task.valid() && cloning.job->account==preview.account &&
        cloning.job->path==preview.path && !p.files && !p.bytes && !p.objects && !p.cancel,__LINE__);
    send(owner,CLONE_CANCEL,BM_CLICK);
    require(p.cancel && !IsWindowEnabled(GetDlgItem(owner,CLONE_CANCEL)),__LINE__);
    cloning.response.set_value({{"ok",false},{"error","已取消"}});tick();
    require(!cloning.job && selected==0 && !localMode && visible()==before &&
        text(owner,STATUS)==status && history==previousHistory && !std::filesystem::exists(custom) &&
        GetFocus()==GetDlgItem(owner,ACCOUNTS),__LINE__);
    require(repoLibrary.locations==std::vector<std::string>{utfPath(parent)},__LINE__);
    repoLibrary.locations=std::move(priorLocations);
    cloning.simulate=false;
}

// Enter the public URL through the real modal dialog, then let the main
// window run the native transfer and open the resulting checkout.
struct PublicCloneDriver {
    ULONGLONG deadline=GetTickCount64()+15000;
    std::filesystem::path target=std::filesystem::absolute(L"public-clone");
    bool filled=false,started=false;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<PublicCloneDriver*>(GetPropW(owner,L"PublicCloneDriver"));
        if(!self || self->started)return;
        CloneDriver::require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,CLONE_URL))return;
        if(!self->filled) {
            self->filled=true;
            set(h,CLONE_SOURCE,L"https://github.com/octocat/Hello-World.git");
            set(h,CLONE_TARGET,self->target.wstring());
        } else if(IsWindowEnabled(GetDlgItem(h,IDOK))) {
            self->started=true;send(h,IDOK,BM_CLICK);
        }
    }
};
// Use the real worker, encrypted record, checkout identity and HTTPS transport.
// Advance only the scheduler clock and age the fixture's FETCH_HEAD.
bool publicScheduledFetch(HWND h,const std::filesystem::path& target) {
    auto verify=[](bool ok,int line) {
        if(!ok){std::cerr<<"Public scheduled fetch check failed at "<<line<<std::endl;std::exit(67);}
    };
    fixtureSettings=std::filesystem::temp_directory_path()/("mygh-fetch-"+std::to_string(GetCurrentProcessId()));
    verify(std::filesystem::create_directory(fixtureSettings),__LINE__);
    auto original=desktop.version;
    auto file=target/L".git"/L"FETCH_HEAD";
    auto prior=std::filesystem::last_write_time(file)-std::chrono::hours(2);
    std::filesystem::last_write_time(file,prior);
    auto identity=desktop.checkout;
    auto repo=desktop.origin.value("repo","");
    auto store=[&](bool on) {
        return repositories::Library::update(recentFolder(),"0",[&](auto& list) {
            list.remember(desktop.path,desktop.origin);
            list.setAutomatic(desktop.path,repo,identity,on);
        });
    };
    verify(identity.is_object() && selected<0 && repo=="octocat/Hello-World",__LINE__);
    repoLibrary=store(true);
    localView.lastFetched=std::time(nullptr)-7200;
    AutomaticFetch timer;
    auto now=GetTickCount64()+FetchProgress::interval;
    timer.check(h,now,std::time(nullptr),true);
    auto run=[&] {
        now+=FetchProgress::interval;
        timer.check(h,now,std::time(nullptr),true);
        verify(fetching.automatic() && fetching.current() && fetching.job->account.empty(),__LINE__);
        auto end=GetTickCount64()+90000;
        while((fetching.job || desktop.task.valid()) && GetTickCount64()<end) {
            pumpFixturePaint();SendMessageW(h,WM_TIMER,1,0);Sleep(20);
        }
        verify(!fetching.job && !desktop.task.valid() && desktop.version==original &&
            text(h,LOCAL_SUMMARY)==L"抓取中保留的草稿",__LINE__);
    };
    store(false); // Another window opted out after this window opened.
    run();
    verify(text(h,STATUS).starts_with(L"自动抓取设置已变化") && std::filesystem::last_write_time(file)==prior,__LINE__);
    repoLibrary=store(true);
    run();
    bool done=text(h,STATUS).starts_with(L"自动抓取完成") && std::filesystem::last_write_time(file)>prior &&
        localView.lastFetched>std::time(nullptr)-3600 && rows.empty();
    if(!done)std::cerr<<"Automatic fetch: "<<toUtf8(text(h,STATUS))<<std::endl;
    std::filesystem::remove_all(fixtureSettings);
    if(done)std::cout<<"PASS public automatic fetch: verified opt-out in a second window, fetched origin and kept the draft"<<std::endl;
    return done;
}
int publicClone() {
    app=GetModuleHandleW(nullptr);
    InitCommonControls();
    if(!LoadLibraryW(L"Msftedit.dll"))return 60;
    ULONG_PTR token=0;
    Gdiplus::GdiplusStartupInput options;
    if(Gdiplus::GdiplusStartup(&token,&options,nullptr)!=Gdiplus::Ok)return 61;
    applyPalette();
    auto h=CreateDialogW(app,MAKEINTRESOURCEW(MAIN),nullptr,mainProc);
    PublicCloneDriver driver;
    if(!h || !SetPropW(h,L"PublicCloneDriver",&driver) || !SetTimer(h,94,40,PublicCloneDriver::tick))return 62;
    ShowWindow(h,SW_SHOWNORMAL);
    SendMessageW(h,WM_COMMAND,GIT_CLONE,0);
    KillTimer(h,94);RemovePropW(h,L"PublicCloneDriver");
    auto path=utfPath(driver.target);
    if(!driver.started || !cloning.job || !cloning.job->account.empty() || cloning.job->path!=path)return 63;
    auto end=GetTickCount64()+90000;
    while((cloning.job || desktop.task.valid()) && GetTickCount64()<end) {
        pumpFixturePaint();SendMessageW(h,WM_TIMER,1,0);
        if(cloning.failed()){std::cerr<<cloning.job->result.dump()<<std::endl;break;}
        Sleep(20);
    }
    bool opened=!cloning.job && !desktop.task.valid() && localMode && desktop.path==path && selected<0 &&
        repoLibrary.locations==std::vector<std::string>{utfPath(driver.target.parent_path())};
    bool fetched=false;
    if(opened) {
        auto version=desktop.version;
        set(h,LOCAL_SUMMARY,L"抓取中保留的草稿");
        SendMessageW(h,WM_COMMAND,GIT_FETCH,0);
        bool started=fetching.visible() && fetching.job->account.empty() && fetching.job->path==path;
        auto finish=GetTickCount64()+90000;
        while((fetching.job || desktop.task.valid()) && GetTickCount64()<finish) {
            pumpFixturePaint();SendMessageW(h,WM_TIMER,1,0);Sleep(20);
        }
        fetched=started && !fetching.job && !desktop.task.valid() && desktop.version==version &&
            rows.empty() && localView.lastFetched>0 && text(h,STATUS).starts_with(L"抓取完成") &&
            text(h,LOCAL_SUMMARY)==L"抓取中保留的草稿";
        if(!fetched)std::cerr<<"Fetch failed: "<<toUtf8(text(h,STATUS))<<std::endl;
        if(fetched)fetched=publicScheduledFetch(h,driver.target);
        if(fetched)fetched=publicReclone(h,driver.target);
        fetching.shutdown();
    }
    if(cloning.job){cloning.job->progress.cancel=true;cloning.job.reset();}
    if(desktop.task.valid())desktop.task.wait();
    DestroyWindow(h);
    Gdiplus::GdiplusShutdown(token);
    if(!opened)return 64;
    if(!fetched)return 66;
    std::cout<<"PASS anonymous native fetch: public repository, nonblocking toolbar and preserved draft"<<std::endl;
    auto state=mygh::local(path,{{"op","changes"}});
    return state.value("ok",false) && state.at("origin").value("repo","")=="octocat/Hello-World" &&
        state.at("rows").empty()?0:65;
}
