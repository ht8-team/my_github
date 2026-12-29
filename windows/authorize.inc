// Only the login hint goes to the URL builder. GitHub's browser session
// controls the actual identity and the initiating app receives the callback.
int authorizationChoice(HWND h,const Directory& d) {
    auto row=send(h,ITEMS,LB_GETCURSEL);
    return size_t(row)<d.visible.size()?d.visible[row]:-1;
}
// Preview and submission share a local-only parse. A blank link must never
// turn an Enter key or a cleared field into a device authorization request.
std::string showAuthorizationChoice(HWND h,const Directory& d) {
    int i=authorizationChoice(h,d);
    bool device=IsDlgButtonChecked(h,HANDOFF_DEVICE)==BST_CHECKED;
    set(h,LOGIN_LINK,device?L"复制验证网址":L"复制授权链接");
    set(h,AUTH_TARGET,device?L"GitHub 设备验证页":L"其他应用提供的 GitHub 授权链接");
    auto raw=device?std::string{}:readField(h,OAUTH_FIELD);
    std::wstring info;
    std::string url;
    if(i<0 || size_t(i)>=accounts.size()) {
        info=L"没有匹配的账号。请检查搜索条件，或添加 GitHub 网页或 Token 账号。";
    } else if(!device && raw.empty()) {
        info=L"粘贴其他应用提供的完整链接。如果对方显示的是一串设备码，请选择「设备码」。";
    } else {
        auto login=accounts.at(i).value("login","");
        auto result=mygh::execute({{"login",login}},{{"op","authorize"},{"link",raw}});
        if(!result.value("ok",false))info=wide(result.value("error","请检查授权链接"));
        else {
            url=result.at("url").get<std::string>();
            if(device) {
                info=L"在网页上手动选择 @"+wide(login)+L"，仅输入你刚在目标应用中申请的设备码。";
            } else {
                set(h,AUTH_TARGET,L"链接中的 Client ID   "+wide(result.value("clientId","")));
                info=L"向 GitHub 提示 @"+wide(login)+L"。如果登录从浏览器发起，请复制链接到原窗口继续。";
            }
        }
    }
    set(h,HANDOFF_ADDRESS,device?wide(url):L"");
    set(h,INFO,info);
    enabled(h,IDOK,!url.empty());enabled(h,LOGIN_LINK,!url.empty());
    return url;
}
INT_PTR CALLBACK authorizeProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto d=reinterpret_cast<Directory*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        d=reinterpret_cast<Directory*>(l);d->forAuthorization=true;
        SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,WEB_HINT,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,ITEMS,LB_SETITEMHEIGHT,0,MulDiv(54,GetDpiForWindow(h),96));
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索账号、分组或备注");
        send(h,OAUTH_FIELD,EM_SETCUEBANNER,TRUE,(LPARAM)L"https://github.com/login/oauth/authorize?…");
        // Accept one extra character so oversize pastes fail core validation
        // instead of silently truncating a state or redirect parameter.
        send(h,OAUTH_FIELD,EM_SETLIMITTEXT,8193);
        CheckRadioButton(h,HANDOFF_LINK,HANDOFF_DEVICE,HANDOFF_LINK);
        filterDirectory(h,*d);showAuthorizationChoice(h,*d);
        SetFocus(GetDlgItem(h,OAUTH_FIELD));return FALSE;
    }
    if(!d)return FALSE;
    if(msg==WM_DRAWITEM && w==ITEMS) {
        drawDirectory(h,*d,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(msg==WM_DRAWITEM && w==ACCOUNT_RULE) {
        auto draw=reinterpret_cast<DRAWITEMSTRUCT*>(l);
        SetDCBrushColor(draw->hDC,dark?RGB(52,61,72):RGB(213,220,228));
        FillRect(draw->hDC,&draw->rcItem,(HBRUSH)GetStockObject(DC_BRUSH));return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int action=LOWORD(w);
    if(action==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(action==HANDOFF_LINK || action==HANDOFF_DEVICE) {
        bool device=action==HANDOFF_DEVICE;
        CheckRadioButton(h,HANDOFF_LINK,HANDOFF_DEVICE,action);
        ShowWindow(GetDlgItem(h,OAUTH_FIELD),device?SW_HIDE:SW_SHOW);
        ShowWindow(GetDlgItem(h,HANDOFF_ADDRESS),device?SW_SHOW:SW_HIDE);
        showAuthorizationChoice(h,*d);return TRUE;
    }
    if((action==QUERY || action==OAUTH_FIELD) && HIWORD(w)==EN_CHANGE) {
        if(action==QUERY) {
            int prior=authorizationChoice(h,*d);
            filterDirectory(h,*d);
            auto found=std::find(d->visible.begin(),d->visible.end(),prior);
            if(found!=d->visible.end())send(h,ITEMS,LB_SETCURSEL,found-d->visible.begin());
        }
        showAuthorizationChoice(h,*d);return TRUE;
    }
    if(action==ITEMS && HIWORD(w)==LBN_SELCHANGE){showAuthorizationChoice(h,*d);return TRUE;}
    if(action!=IDOK && action!=LOGIN_LINK)return FALSE;
    auto url=showAuthorizationChoice(h,*d);
    if(url.empty())return TRUE;
    if(action==LOGIN_LINK) {
        auto login=accounts.at(authorizationChoice(h,*d)).value("login","");
        Reader link;link.original=url;
        auto message=L"已复制，请在目标浏览器中打开并核对 @"+wide(login)+L"。请勿转发。";
        link.copy(h,message.c_str(),INFO,true);
    } else if(browser(h,url))EndDialog(h,IDOK);
    return TRUE;
}
