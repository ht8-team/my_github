void proxyAssignmentWindows(HWND owner) {
    auto check=[](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Proxy assignment failed at "<<line<<std::endl;
        std::exit(451);
    };
    auto wait=[&](HWND h,std::future<Json>& task,int timer) {
        check(task.valid() && task.wait_for(3s)==std::future_status::ready,__LINE__);
        SendMessageW(h,WM_TIMER,timer,0);
        check(!task.valid(),__LINE__);
    };
    auto original=accounts;
    auto base=preferences;
    auto previousFolder=fixtureSettings;
    fixtureSettings/=L"proxy-assignment";
    auto folder=fixtureSettings/L"pool-accounts";
    accounts[0]["token"]="synthetic";
    accounts[0]["password"]="manual";
    accounts.push_back({{"id","103"},{"login","release-demo"},{"mode","direct"}});
    accounts.push_back({{"id","104"},{"login","design-demo"},{"mode","direct"}});
    accounts.push_back({{"id","105"},{"login","work-demo"},{"mode","direct"}});
    for(auto& p:accounts)vault::save(p,folder);

    Editor e;e.data=accounts.front();e.index=0;
    auto editor=CreateDialogParamW(app,MAKEINTRESOURCEW(ACCOUNT),owner,editProc,LPARAM(&e));
    check(editor && text(editor,POOL_PORT)==L"61234",__LINE__);
    ShowWindow(editor,SW_SHOWNOACTIVATE);
    set(editor,POOL_PORT,L"65536");send(editor,ASSIGN_PROXY,BM_CLICK);
    check(!e.task.valid() && text(editor,INFO).find(L"65535")!=std::wstring::npos,__LINE__);
    for(auto value:{L"62001",L"62002"}) {
        set(editor,POOL_PORT,value);send(editor,ASSIGN_PROXY,BM_CLICK);
        wait(editor,e.task,2);
        check(text(editor,SERVER)==L"proxy.example.invalid" && text(editor,PASS_INPUT)==L"manual" &&
              !text(editor,INFO).empty() && !e.assigning && preferences==base,__LINE__);
    }
    set(editor,POOL_PORT,L"62345");send(editor,ASSIGN_PROXY,BM_CLICK);
    wait(editor,e.task,2);
    check(text(editor,SERVER)==L"127.0.0.1" && text(editor,PORT_INPUT)==L"20001" && accountRoute(editor)==1 &&
          text(editor,PASS_INPUT).empty() && e.data==accounts.front() && prefs::Settings::read(fixtureSettings).proxyApiPort==62345 &&
          snapshot(editor,L"account-assigned"),__LINE__);
    auto p=e.data;rememberListener(p,e.assigned,e.assigned);
    check(p.at("listenerId")=="demo-a",__LINE__);
    auto manual=e.assigned;manual["port"]=23456;rememberListener(p,e.assigned,manual);
    check(!p.contains("listenerId"),__LINE__);
    DestroyWindow(editor);

    ProxyAssignment form;form.indices={0,1,2,3,4};
    auto h=CreateDialogParamW(app,MAKEINTRESOURCEW(PROXY_POOL_DIALOG),owner,ProxyAssignment::window,LPARAM(&form));
    check(h && text(h,POOL_PORT)==L"62345",__LINE__);
    ShowWindow(h,SW_SHOWNOACTIVATE);
    wait(h,form.task,17);
    auto dc=GetDC(h);
    auto cols=form.columns(h,dc);
    int routeWidth=labelWidth(dc,L"→   SOCKS5  20002",compactBold);
    int exitWidth=labelWidth(dc,L"255.255.255.255",smallFont);
    ReleaseDC(h,dc);
    RECT area{};GetClientRect(GetDlgItem(h,ITEMS),&area);
    check(IsWindowVisible(GetDlgItem(h,POOL_COLUMNS)) && cols.exit-cols.next-px(h,8)>=routeWidth &&
          area.right-cols.exit-px(h,6)>=exitWidth,__LINE__);
    check(form.targets==std::vector<int>{1,2,3,4} && form.plan.size()==4 &&
          form.plan[0].port==20001 && form.plan[1].port==20003 && form.plan[2].port==20002 &&
          form.plan[3].port==20001 && snapshot(h,L"proxy-pool"),__LINE__);
    send(h,POOL_DISTINCT,BM_CLICK);
    check(form.plan[1].port==20002,__LINE__);
    send(h,POOL_ALL,BM_CLICK);
    check(form.plan.size()==5 && text(h,INFO).find(L"手动代理")!=std::wstring::npos,__LINE__);
    send(h,POOL_DEFAULTS,BM_CLICK);send(h,POOL_DISTINCT,BM_CLICK);
    set(h,POOL_PORT,L"62001");
    check(form.plan.empty() && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
    send(h,POOL_RELOAD,BM_CLICK);wait(h,form.task,17);
    check(form.plan.empty() && text(h,INFO)==noListeners && snapshot(h,L"proxy-pool-empty"),__LINE__);
    set(h,POOL_PORT,L"62345");send(h,POOL_RELOAD,BM_CLICK);wait(h,form.task,17);
    check(form.plan.size()==4 && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
    auto changed=accounts.back();changed["note"]="updated elsewhere";vault::save(changed,folder);
    size_t saved=0;
    bool stale=false;
    try {form.saveRoutes(folder,saved);}catch(const std::runtime_error&){stale=true;}
    check(stale && !saved && accounts[1].at("mode")=="direct",__LINE__);
    vault::save(accounts.back(),folder);
    form.saveRoutes(folder,saved);
    check(saved==4 && selected==0 && accounts[0].at("password")=="manual" && accounts[0].at("token")=="synthetic" &&
          accounts[1].at("listenerId")=="demo-a" && accounts[2].at("port")==20003 && accounts[4].at("port")==20001,__LINE__);
    auto disk=vault::load(folder);
    for(auto& entry:accounts)check(std::find(disk.begin(),disk.end(),entry)!=disk.end(),__LINE__);
    form.endpoints->at(0).port=20111;
    form.preview(h);
    check(form.plan.front().port==20111 && form.plan.back().port==20111,__LINE__);
    DestroyWindow(h);
    std::filesystem::remove_all(fixtureSettings);
    fixtureSettings=previousFolder;preferences=base;accounts=std::move(original);
    std::cout<<"PASS proxy preview, single assignment, stale DPAPI record and retained node identity"<<std::endl;
}
