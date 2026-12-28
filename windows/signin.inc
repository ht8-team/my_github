// Keep GitHub credentials in the browser. The first-run form collects the
// public application ID only. Reuse the full editor for proxy configuration.
void initSignIn(HWND h,Editor& editor) {
    bool browserFlow=!mygh::exchangeOrigin().empty();
    bool setup=!browserFlow && loginClient(editor.data).empty();
    editor.setup=setup;
    send(h,LOGIN_TITLE,WM_SETFONT,(WPARAM)heading,TRUE);
    send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
    if(setup)set(h,LOGIN_TITLE,L"首次设置 GitHub 登录");
    set(h,WEB_HINT,setup?L"账号密码只在 GitHub 官网输入。未配置网页授权时，可直接选「Token 登录」，无需注册应用。":browserFlow?
        L"在 GitHub.com 输入账号密码或使用通行密钥。授权后，请允许浏览器返回 MyGitHub。":
        L"获取设备码后，在 GitHub.com 使用账号密码或通行密钥登录。授权后，Windows 会加密保存登录凭据。");
    set(h,INFO,setup?L"要用浏览器登录，请注册自己的 OAuth App 并开启 Device Flow。这里只填公开 Client ID，勿填密码或 Client Secret。":
        L"应用当前直连，浏览器使用自己的网络设置。请在 GitHub 官网核对要登录的账号和权限。");
    if(editor.forClone)set(h,INFO,L"应用当前直连。克隆私有仓库需授予仓库权限，也可选择具有读取权限的 Token。");
    if(editor.forPublish)set(h,INFO,L"应用当前直连。发布仓库请勾选「仓库读写和通知」，或使用具备建仓和推送权限的 Token。");
    if(setup) {
        send(h,OAUTH_FIELD,EM_SETCUEBANNER,TRUE,(LPARAM)L"填写公开 Client ID");
        enabled(h,IDOK,false);SetFocus(GetDlgItem(h,OAUTH_FIELD));
        return;
    }
    for(int id:{DEVICE_CLIENT,OAUTH_FIELD,REGISTER_APP})ShowWindow(GetDlgItem(h,id),SW_HIDE);
    int cut=dialogFieldRect(h,GetDlgItem(h,WEB_SCOPE),0).top-dialogFieldRect(h,GetDlgItem(h,DEVICE_CLIENT),0).top;
    for(int id:{WEB_SCOPE,NOTICE_SCOPE,INFO,ACCOUNT_RULE,LOGIN_TOKEN,ACCOUNT_MORE,IDCANCEL,IDOK}) {
        auto item=GetDlgItem(h,id);
        auto r=dialogFieldRect(h,item,0);
        SetWindowPos(item,nullptr,r.left,r.top-cut,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    RECT rect{};GetWindowRect(h,&rect);
    SetWindowPos(h,nullptr,rect.left,rect.top+cut/2,rect.right-rect.left,rect.bottom-rect.top-cut,SWP_NOZORDER|SWP_NOACTIVATE);
    if(browserFlow)set(h,IDOK,L"继续登录");
    SetFocus(GetDlgItem(h,IDOK));
}
