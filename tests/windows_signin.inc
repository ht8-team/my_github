// No real authorization is started. Drive the same quick and advanced
// dialogs used by the welcome page and preserve the user's scope choice.
struct SignInDriver {
    int step=0;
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
            require(!GetDlgItem(h,TOKEN_INPUT) && !GetDlgItem(h,PASS_INPUT) &&
                text(h,WEB_HINT).find(L"账号密码")!=std::wstring::npos && snapshot(h,L"signin"),__LINE__);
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
            require(IsDlgButtonChecked(h,AUTH_WEB)==BST_CHECKED &&
                IsDlgButtonChecked(h,WEB_SCOPE)==BST_CHECKED && !IsWindowEnabled(GetDlgItem(h,NOTICE_SCOPE)) &&
                (!e->setup || e->data.at("client")=="example_client_id") && !e->task.valid(),__LINE__);
            send(h,NET_SOCKS,BM_CLICK);
            require(accountRoute(h)==2 && IsWindowVisible(GetDlgItem(h,SERVER)),__LINE__);
            ++self->step;send(h,IDCANCEL,BM_CLICK);
        }
    }
};
void signInWindows(HWND owner) {
    auto require=SignInDriver::require;
    SignInDriver driver;
    require(SetPropW(owner,L"SignInDriver",&driver) && SetTimer(owner,93,40,SignInDriver::tick),__LINE__);
    SendMessageW(owner,WM_COMMAND,QUICK_LOGIN,0);
    KillTimer(owner,93);RemovePropW(owner,L"SignInDriver");
    require(driver.step==2 && accounts.empty() && selected<0,__LINE__);
    Editor known;known.quick=true;known.data={{"client","example_client_id"}};
    auto h=CreateDialogParamW(app,MAKEINTRESOURCEW(SIGNIN_DIALOG),owner,editProc,(LPARAM)&known);
    require(h && snapshot(h,L"signin-ready") && !IsWindowVisible(GetDlgItem(h,OAUTH_FIELD)) &&
        !IsWindowVisible(GetDlgItem(h,REGISTER_APP)) && IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
    DestroyWindow(h);
    accounts={Json{{"id","101"},{"login","first"}},Json{{"id","102"},{"login","second"}}};
    Editor existing;existing.index=0;existing.data=accounts.front();existing.save=true;
    h=CreateDialogParamW(app,MAKEINTRESOURCEW(ACCOUNT),owner,editProc,(LPARAM)&existing);
    std::promise<Json> reply;existing.task=reply.get_future();
    reply.set_value({{"ok",true},{"id","102"},{"login","second"}});
    SendMessageW(h,WM_TIMER,2,0);
    require(IsWindow(h) && existing.data==accounts.front() && text(h,INFO).find(L"账号不同")!=std::wstring::npos,__LINE__);
    DestroyWindow(h);accounts.clear();
}
