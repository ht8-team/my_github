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
    CloneForm form{job};
    auto h=CreateDialogParamW(app,MAKEINTRESOURCEW(CLONE_DIALOG),owner,cloneProc,(LPARAM)&form);
    require(h && form.url && !form.catalog.valid() && text(h,CLONE_TARGET).ends_with(L"my_github"),__LINE__);
    set(h,CLONE_TARGET,folder.wstring());
    require(waitForClonePath(h,form) && job.path==utfPath(folder) && snapshot(h,L"clone"),__LINE__);
    for(auto invalid:{L"https://github.com.invalid/owner/repo",L"owner/repo.git.git",L"git@github.com:owner/repo"}) {
        set(h,CLONE_SOURCE,invalid);
        require(!IsWindowEnabled(GetDlgItem(h,IDOK)) && job.path.empty() && !job.query.contains("repo"),__LINE__);
    }
    set(h,CLONE_SOURCE,L"https://github.com/ht8-team/my_github.git");
    set(h,CLONE_TARGET,(parent/L"src").wstring());
    require(!waitForClonePath(h,form) && text(h,INFO).find(L"已存在")!=std::wstring::npos && snapshot(h,L"clone-existing"),__LINE__);
    set(h,CLONE_TARGET,(parent/L"NUL").wstring());
    require(!waitForClonePath(h,form),__LINE__);
    set(h,CLONE_TARGET,folder.wstring());
    form.due=1;form.pollPath(h);
    set(h,CLONE_TARGET,(parent/L"src").wstring());
    require(!waitForClonePath(h,form) && job.path.empty(),__LINE__);
    set(h,CLONE_TARGET,folder.wstring());
    form.targets[0].parent=parent;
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
}
