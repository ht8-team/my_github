// No real authorization is started. Drive the same quick and advanced
// dialogs used by the welcome page and preserve the user's scope choice.
struct SignInDriver {
    int step=0;
    bool token=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Sign-in check failed at "<<line<<std::endl;std::exit(253);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<SignInDriver*>(GetPropW(owner,L"SignInDriver"));
        if(!self || self->step==2)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h))return;
        auto e=reinterpret_cast<Editor*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!e)return;
        if(self->step==0 && GetDlgItem(h,ACCOUNT_MORE)) {
            bool setup=mygh::defaultClient().empty() && mygh::exchangeOrigin().empty();
            require(e->setup==setup && (IsWindowVisible(GetDlgItem(h,OAUTH_FIELD))!=FALSE)==setup &&
                (IsWindowVisible(GetDlgItem(h,REGISTER_APP))!=FALSE)==setup,__LINE__);
            require(!GetDlgItem(h,TOKEN_INPUT) && !GetDlgItem(h,PASS_INPUT) &&
                text(h,WEB_HINT).find(L"账号密码")!=std::wstring::npos && snapshot(h,L"signin"),__LINE__);
            if(self->token) {
                require(IsWindowEnabled(GetDlgItem(h,LOGIN_TOKEN)),__LINE__);
                ++self->step;send(h,LOGIN_TOKEN,BM_CLICK);return;
            }
            if(e->setup) {
                set(h,OAUTH_FIELD,L"invalid id");
                SendMessageW(h,WM_COMMAND,IDOK,0);
                require(!IsWindowEnabled(GetDlgItem(h,IDOK)) && !e->task.valid(),__LINE__);
                set(h,OAUTH_FIELD,L"example_client_id");
            }
            require(IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            send(h,NOTICE_SCOPE,BM_CLICK);send(h,WEB_SCOPE,BM_CLICK);
            require(!IsWindowEnabled(GetDlgItem(h,NOTICE_SCOPE)) &&
                IsDlgButtonChecked(h,NOTICE_SCOPE)==BST_UNCHECKED,__LINE__);
            ++self->step;send(h,ACCOUNT_MORE,BM_CLICK);
        } else if(self->step==1 && GetDlgItem(h,AUTH_WEB)) {
            if(self->token) {
                require(IsDlgButtonChecked(h,AUTH_TOKEN)==BST_CHECKED && IsWindowVisible(GetDlgItem(h,TOKEN_INPUT)) &&
                    !e->task.valid() && !e->data.contains("client"),__LINE__);
                ++self->step;send(h,IDCANCEL,BM_CLICK);return;
            }
            require(IsDlgButtonChecked(h,AUTH_WEB)==BST_CHECKED &&
                IsDlgButtonChecked(h,WEB_SCOPE)==BST_CHECKED && !IsWindowEnabled(GetDlgItem(h,NOTICE_SCOPE)) &&
                (!e->setup || e->data.at("client")=="example_client_id") && !e->task.valid(),__LINE__);
            send(h,NET_SOCKS,BM_CLICK);
            require(accountRoute(h)==2 && IsWindowVisible(GetDlgItem(h,SERVER)),__LINE__);
            ++self->step;send(h,IDCANCEL,BM_CLICK);
        }
    }
};
void checkLoginClipboard(HWND h,const std::wstring& expected) {
    auto require=SignInDriver::require;
    require(text(h,INFO).starts_with(L"已复制") && OpenClipboard(h),__LINE__);
    auto memory=GetClipboardData(CF_UNICODETEXT);
    auto data=static_cast<const wchar_t*>(GlobalLock(memory));
    bool same=data && expected==data;
    if(data)GlobalUnlock(memory);
    bool localOnly=IsClipboardFormatAvailable(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"));
    EmptyClipboard();CloseClipboard();
    require(same && localOnly,__LINE__);
}
void signInWindows(HWND owner) {
    auto require=SignInDriver::require;
    for(bool token:{false,true}) {
        SignInDriver driver;driver.token=token;
        require(SetPropW(owner,L"SignInDriver",&driver) && SetTimer(owner,93,40,SignInDriver::tick),__LINE__);
        SendMessageW(owner,WM_COMMAND,QUICK_LOGIN,0);
        KillTimer(owner,93);RemovePropW(owner,L"SignInDriver");
        require(driver.step==2 && accounts.empty() && selected<0,__LINE__);
    }
    DeviceFlow web;web.web=true;web.service="https://login.example.test";
    web.url="https://github.com/login/oauth/authorize?client_id=localfixture&prompt=select_account&state=synthetic";
    auto chooser=CreateDialogParamW(app,MAKEINTRESOURCEW(WEB_DIALOG),owner,deviceProc,(LPARAM)&web);
    require(chooser!=nullptr,__LINE__);
    KillTimer(chooser,5);
    require(!web.task.valid() && snapshot(chooser,L"login-browser"),__LINE__);
    send(chooser,LOGIN_LINK,BM_CLICK);
    checkLoginClipboard(chooser,wide(web.url));
    std::promise<Json> denied;web.task=denied.get_future();
    denied.set_value({{"ok",false},{"error","synthetic"}});
    SendMessageW(chooser,WM_TIMER,5,0);
    require(!IsWindowEnabled(GetDlgItem(chooser,LOGIN_LINK)) && web.url.empty(),__LINE__);
    DestroyWindow(chooser);
    Editor known;known.quick=true;known.data={{"client","example_client_id"}};
    auto h=CreateDialogParamW(app,MAKEINTRESOURCEW(SIGNIN_DIALOG),owner,editProc,(LPARAM)&known);
    require(h && snapshot(h,L"signin-ready") && !IsWindowVisible(GetDlgItem(h,OAUTH_FIELD)) &&
        !IsWindowVisible(GetDlgItem(h,REGISTER_APP)) && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
    DestroyWindow(h);
    accounts={Json{{"id","101"},{"login","first"}},Json{{"id","102"},{"login","second"}}};
    accounts[1].update({{"mode","socks5"},{"group","研发"},{"token","fixture-only"}});
    accounts.push_back({{"id","103"},{"login","ssh-only"},{"sshRepo","demo/test"}});
    selected=0;
    Directory choices;
    auto auth=CreateDialogParamW(app,MAKEINTRESOURCEW(AUTHORIZE_DIALOG),owner,authorizeProc,(LPARAM)&choices);
    require(auth && choices.visible.size()==2 && authorizationChoice(auth,choices)==0 &&
        IsDlgButtonChecked(auth,HANDOFF_LINK)==BST_CHECKED && !IsWindowEnabled(GetDlgItem(auth,IDOK)) &&
        !IsWindowEnabled(GetDlgItem(auth,LOGIN_LINK)) && snapshot(auth,L"authorize-empty"),__LINE__);
    send(auth,HANDOFF_DEVICE,BM_CLICK);
    require(!IsWindowVisible(GetDlgItem(auth,OAUTH_FIELD)) && IsWindowVisible(GetDlgItem(auth,HANDOFF_ADDRESS)) &&
        text(auth,HANDOFF_ADDRESS)==L"https://github.com/login/device" &&
        IsWindowEnabled(GetDlgItem(auth,IDOK)) && snapshot(auth,L"authorize-device"),__LINE__);
    set(auth,QUERY,L"ssh-only");
    require(choices.visible.empty() && !IsWindowEnabled(GetDlgItem(auth,LOGIN_LINK)) &&
        !IsWindowEnabled(GetDlgItem(auth,IDOK)),__LINE__);
    set(auth,QUERY,L"研发");
    require(authorizationChoice(auth,choices)==1 && text(auth,INFO).find(L"@second")!=std::wstring::npos,__LINE__);
    send(auth,LOGIN_LINK,BM_CLICK);
    checkLoginClipboard(auth,L"https://github.com/login/device");
    send(auth,HANDOFF_LINK,BM_CLICK);
    require(IsWindowVisible(GetDlgItem(auth,OAUTH_FIELD)) && !IsWindowVisible(GetDlgItem(auth,HANDOFF_ADDRESS)) &&
        !IsWindowEnabled(GetDlgItem(auth,IDOK)),__LINE__);
    set(auth,OAUTH_FIELD,L"https://example.invalid/login/oauth/authorize?client_id=localfixture");
    require(text(auth,INFO).find(L"仅接受")!=std::wstring::npos && !IsWindowEnabled(GetDlgItem(auth,LOGIN_LINK)) &&
        !IsWindowEnabled(GetDlgItem(auth,IDOK)),__LINE__);
    set(auth,QUERY,L"");
    require(authorizationChoice(auth,choices)==1,__LINE__);
    send(auth,ITEMS,LB_SETCURSEL,1);
    SendMessageW(auth,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
    std::wstring example=L"https://github.com/login/oauth/authorize?client_id=localfixture&state=a%2Bb&code_challenge=fixture";
    set(auth,OAUTH_FIELD,example+L"&login=old&prompt=none");
    require(text(auth,INFO).find(L"@second")!=std::wstring::npos && text(auth,AUTH_TARGET).ends_with(L"localfixture") &&
        IsWindowEnabled(GetDlgItem(auth,IDOK)) && snapshot(auth,L"authorize-account"),__LINE__);
    send(auth,HANDOFF_DEVICE,BM_CLICK);
    require(text(auth,AUTH_TARGET).find(L"localfixture")==std::wstring::npos,__LINE__);
    send(auth,LOGIN_LINK,BM_CLICK);
    checkLoginClipboard(auth,L"https://github.com/login/device");
    send(auth,HANDOFF_LINK,BM_CLICK);
    send(auth,LOGIN_LINK,BM_CLICK);
    checkLoginClipboard(auth,example+L"&prompt=select_account&login=second");
    set(auth,OAUTH_FIELD,example+L"&client_id=duplicate");
    require(!IsWindowEnabled(GetDlgItem(auth,LOGIN_LINK)) && text(auth,AUTH_TARGET).find(L"localfixture")==std::wstring::npos,__LINE__);
    set(auth,OAUTH_FIELD,L"");
    SendMessageW(auth,WM_COMMAND,LOGIN_LINK,0);
    require(!IsWindowEnabled(GetDlgItem(auth,IDOK)) && !IsWindowEnabled(GetDlgItem(auth,LOGIN_LINK)) &&
        !IsClipboardFormatAvailable(CF_UNICODETEXT) && selected==0 && accounts.at(1).at("token")=="fixture-only",__LINE__);
    DestroyWindow(auth);selected=-1;accounts.pop_back();
    Editor existing;existing.index=0;existing.data=accounts.front();existing.save=true;
    h=CreateDialogParamW(app,MAKEINTRESOURCEW(ACCOUNT),owner,editProc,(LPARAM)&existing);
    std::promise<Json> reply;existing.task=reply.get_future();
    reply.set_value({{"ok",true},{"id","102"},{"login","second"}});
    SendMessageW(h,WM_TIMER,2,0);
    require(IsWindow(h) && existing.data==accounts.front() && text(h,INFO).find(L"账号不同")!=std::wstring::npos,__LINE__);
    DestroyWindow(h);
    Editor imported;imported.restoring=true;imported.save=true;imported.data=accounts.front();
    h=CreateDialogParamW(app,MAKEINTRESOURCEW(ACCOUNT),owner,editProc,(LPARAM)&imported);
    std::promise<Json> wrong;imported.task=wrong.get_future();
    wrong.set_value({{"ok",true},{"id","102"},{"login","second"}});
    SendMessageW(h,WM_TIMER,2,0);
    require(IsWindow(h) && text(h,INFO).find(L"备份账号不同")!=std::wstring::npos,__LINE__);
    DestroyWindow(h);accounts.clear();
}
