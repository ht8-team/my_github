// Only the login hint goes to the URL builder. GitHub's browser session
// controls the actual identity and the initiating app receives the callback.
int authorizationChoice(HWND h,const Directory& d) {
    auto row=send(h,ITEMS,LB_GETCURSEL);
    return size_t(row)<d.visible.size()?d.visible[row]:-1;
}
void showAuthorizationChoice(HWND h,const Directory& d) {
    int i=authorizationChoice(h,d);
    bool device=GetWindowTextLengthW(GetDlgItem(h,OAUTH_FIELD))==0;
    set(h,LOGIN_LINK,device?L"复制验证网址":L"复制授权链接");
    enabled(h,IDOK,i>=0);enabled(h,LOGIN_LINK,i>=0);
    if(i<0) {
        set(h,INFO,L"没有匹配的账号。请检查搜索条件，或先添加 GitHub 网页或 Token 账号。");
        return;
    }
    auto name=wide(display(accounts.at(i)));
    set(h,INFO,device?L"链接留空将打开设备验证页。请手动选择 "+name+L"，仅输入你本人刚在其他应用中申请的设备码。":
        L"将向 GitHub 提示 "+name+L"。如果发起应用依赖原浏览器会话，请在原窗口继续。");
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
    if((action==QUERY || action==OAUTH_FIELD) && HIWORD(w)==EN_CHANGE) {
        if(action==QUERY)filterDirectory(h,*d);
        showAuthorizationChoice(h,*d);return TRUE;
    }
    if(action==ITEMS && HIWORD(w)==LBN_SELCHANGE){showAuthorizationChoice(h,*d);return TRUE;}
    if(action!=IDOK && action!=LOGIN_LINK)return FALSE;
    auto index=authorizationChoice(h,*d);
    if(index<0 || size_t(index)>=accounts.size())return TRUE;
    auto raw=readField(h,OAUTH_FIELD);
    auto login=accounts.at(index).value("login","");
    auto result=mygh::execute({{"login",login}},{{"op","authorize"},{"link",raw}});
    if(!result.value("ok",false)){set(h,INFO,wide(result.value("error","")));return TRUE;}
    auto url=result.value("url","");
    if(action==LOGIN_LINK) {
        Reader link;link.original=url;
        auto message=L"已复制，请在目标浏览器中打开并核对 @"+wide(login)+L"。请勿转发。";
        link.copy(h,message.c_str(),INFO,true);
    } else if(browser(h,url))EndDialog(h,IDOK);
    return TRUE;
}
