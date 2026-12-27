INT_PTR CALLBACK switchProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        auto& request=*reinterpret_cast<const Json*>(l);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        auto from=wide(request.at("version").value("branch",""));
        auto to=wide(request.value("target",""));
        set(h,SWITCH_FROM,L"将更改留在  "+from);
        set(h,SWITCH_TO,L"将更改带到  "+to);
        CheckRadioButton(h,SWITCH_LEAVE,SWITCH_BRING,SWITCH_LEAVE);
        return TRUE;
    }
    if(msg==WM_COMMAND) {
        switch(LOWORD(w)) {
            case SWITCH_FROM:case SWITCH_TO:
                CheckRadioButton(h,SWITCH_LEAVE,SWITCH_BRING,LOWORD(w)==SWITCH_FROM?SWITCH_LEAVE:SWITCH_BRING);
                return TRUE;
            case IDOK:
                EndDialog(h,IsDlgButtonChecked(h,SWITCH_BRING)==BST_CHECKED?SWITCH_BRING:SWITCH_LEAVE);return TRUE;
            case IDCANCEL:EndDialog(h,IDCANCEL);return TRUE;
        }
    }
    return FALSE;
}
