struct LineDiscardDriver {
    bool cancel,restore,one;
    const wchar_t* shot;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<LineDiscardDriver*>(GetPropW(owner,L"LineDiscardDriver"));
        if(!driver || driver->seen)return;
        auto check=DiscardDriver::check;
        check(GetTickCount64()<driver->deadline,__LINE__);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg) || !GetDlgItem(dlg,DISCARD_LIST))return;
        auto body=text(dlg,DISCARD_LIST);
        if(text(dlg,IDCANCEL)==L"关闭")std::cerr<<"Discard review: "<<toUtf8(body)<<std::endl;
        check(text(dlg,IDCANCEL)!=L"关闭",__LINE__);
        if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)))return;
        driver->seen=true;
        check(body.find(L"workspace.cpp")!=body.npos && text(dlg,INFO).find(L"暂存区保持不变")!=body.npos &&
            GetFocus()==GetDlgItem(dlg,IDCANCEL),__LINE__);
        if(!driver->restore) {
            check(body.find(L"+30")!=body.npos && body.find(L"refreshRow(030)")!=body.npos &&
                  (body.find(L"-30")==body.npos)==driver->one && body.find(L"(090)")==body.npos,__LINE__);
        }
        check(snapshot(dlg,driver->shot),__LINE__);
        send(dlg,driver->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
    void run(HWND h) {
        auto check=DiscardDriver::check;
        check(SetPropW(h,L"LineDiscardDriver",this) && SetTimer(h,99,40,tick),__LINE__);
        if(restore)SendMessageW(h,WM_COMMAND,DISCARD_RESTORE,0);
        else send(h,PATCH_VIEW,WM_KEYDOWN,VK_DELETE);
        KillTimer(h,99);RemovePropW(h,L"LineDiscardDriver");
        check(seen,__LINE__);
    }
};
