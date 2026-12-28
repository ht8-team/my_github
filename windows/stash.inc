INT_PTR CALLBACK switchProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        auto& request=*reinterpret_cast<const Json*>(l);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        auto from=wide(request.at("version").value("branch",""));
        auto to=wide(request.value("target",""));
        if(request.value("op","")=="checkoutCommit") {
            SetWindowTextW(h,L"检出历史提交");to=L"提交 "+to.substr(0,8);set(h,IDOK,L"检出提交");
        }
        bool detached=request.at("version").value("detached",false);
        if(detached) {
            set(h,SWITCH_LEAVE,L"将更改搁置在原分支");
            enabled(h,SWITCH_LEAVE,false);
            set(h,INFO,L"分离 HEAD 没有所属分支。若要保留独立副本，请取消并从当前提交新建分支。");
        } else set(h,SWITCH_LEAVE,L"将更改留在  "+from);
        set(h,SWITCH_BRING,L"将更改带到  "+to);
        CheckRadioButton(h,SWITCH_LEAVE,SWITCH_BRING,detached?SWITCH_BRING:SWITCH_LEAVE);
        return TRUE;
    }
    if(msg==WM_COMMAND) {
        switch(LOWORD(w)) {
            case IDOK:
                EndDialog(h,IsDlgButtonChecked(h,SWITCH_BRING)==BST_CHECKED?SWITCH_BRING:SWITCH_LEAVE);return TRUE;
            case IDCANCEL:EndDialog(h,IDCANCEL);return TRUE;
        }
    }
    return FALSE;
}
