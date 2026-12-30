// Print only the synthetic app's own windows. PrintWindow does not include
// owned popups, so composite the actual picker and the measured shade windows
// at their screen coordinates. Never capture other runner windows or desktops.
bool printFoldout(HWND h,HDC target,HWND picker) {
    auto& state=*reinterpret_cast<Picker*>(GetWindowLongPtrW(picker,DWLP_USER));
    auto& foldout=state.foldout;
    auto rect=[&](HWND window) {
        RECT r{};GetWindowRect(window,&r);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);return r;
    };
    auto panel=rect(picker),button=rect(GetDlgItem(h,state.anchor));
    RECT body{};GetClientRect(h,&body);
    auto fail=[&](int line) {
        std::cerr<<"Foldout check "<<line<<" panel "<<panel.left<<","<<panel.top<<","
                 <<panel.right<<","<<panel.bottom<<" button "<<button.left<<","<<button.bottom
                 <<" owner "<<body.right<<","<<body.bottom<<" anchor "<<state.anchor<<std::endl;
        return false;
    };
    if(!IsWindowVisible(picker) || panel.top!=button.bottom || panel.left!=button.left ||
       panel.bottom!=body.bottom || panel.right!=(state.repository()?button.right:button.left+px(h,365)) ||
       !foldout.button || GetPropW(foldout.button,L"MyGitHub.Foldout")!=picker ||
       !IsWindowVisible(foldout.branch) || !IsWindowVisible(foldout.repository) ||
       GetPixel(target,button.left+3,button.top+3)!=surface)return fail(__LINE__);
    for(auto [sheet,expected]:{std::pair{foldout.left,RECT{0,panel.top,panel.left,body.bottom}},
                               std::pair{foldout.right,RECT{panel.right,panel.top,body.right,body.bottom}}}) {
        if(IsRectEmpty(&expected)) {
            if(sheet)return fail(__LINE__);
            continue;
        }
        BYTE opacity=0;DWORD flags=0;
        auto bounds=rect(sheet);
        if(!sheet || !IsWindowVisible(sheet) || !EqualRect(&bounds,&expected) ||
           !GetLayeredWindowAttributes(sheet,nullptr,&opacity,&flags) ||
           !(flags&LWA_ALPHA) || opacity!=(dark?128:102) ||
           SendMessageW(sheet,WM_MOUSEACTIVATE,WPARAM(h),0)!=MA_NOACTIVATE)return fail(__LINE__);
        Gdiplus::Graphics graphics(target);
        Gdiplus::SolidBrush shade(Gdiplus::Color(opacity,0,0,0));
        graphics.FillRectangle(&shade,int(bounds.left),int(bounds.top),
                               int(bounds.right-bounds.left),int(bounds.bottom-bounds.top));
    }
    auto dc=GetDC(picker);
    int width=panel.right-panel.left,height=panel.bottom-panel.top;
    auto layer=CreateCompatibleDC(dc);
    auto image=CreateCompatibleBitmap(dc,width,height);
    auto saved=SelectObject(layer,image);
    bool ok=PrintWindow(picker,layer,PW_CLIENTONLY)!=FALSE;
    if(ok)ok=BitBlt(target,panel.left,panel.top,width,height,layer,0,0,SRCCOPY)!=FALSE;
    SelectObject(layer,saved);DeleteObject(image);DeleteDC(layer);ReleaseDC(picker,dc);
    if(ok && (state.directories() || state.branchPanel()) && state.repoTips.card && IsWindowVisible(state.repoTips.card)) {
        auto card=state.repoTips.card;
        auto bounds=rect(card);
        int savedDc=SaveDC(target);
        SetViewportOrgEx(target,bounds.left,bounds.top,nullptr);
        ok=PrintWindow(card,target,PW_CLIENTONLY)!=FALSE;
        RestoreDC(target,savedDc);
    }
    return ok || fail(__LINE__);
}

// GW_ENABLEDPOPUP can point at a non-activating companion. Prefer the
// associated dropdown, then fall back to other dialogs (rename, compare…).
HWND pickerTestPopup(HWND main) {
    for(int id:{BRANCH_PICK,REPOSITORY,WORKTREE_PICK}) {
        auto panel=HWND(GetPropW(GetDlgItem(main,id),L"MyGitHub.Foldout"));
        if(panel && IsWindowVisible(panel))return panel;
    }
    auto active=GetActiveWindow();
    if(active && GetWindow(active,GW_OWNER)==main && IsWindowVisible(active))return active;
    return GetWindow(main,GW_ENABLEDPOPUP);
}
struct FoldoutDriver {
    int part;
    bool clicked=false;
    ULONGLONG deadline=GetTickCount64()+8000;
    static void CALLBACK tick(HWND main,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<FoldoutDriver*>(GetPropW(main,L"Test.Foldout"));
        if(!driver)return;
        auto picker=pickerTestPopup(main);
        if(GetTickCount64()>driver->deadline) {
            std::cerr<<"Foldout timeout "<<driver->part<<" owner "<<(picker==main)
                     <<" visible "<<IsWindowVisible(picker)<<" list "<<bool(GetDlgItem(picker,PICKER_LIST))
                     <<" clicked "<<driver->clicked<<" focus "<<GetDlgCtrlID(GetFocus())<<std::endl;
            std::exit(226);
        }
        if(!picker || picker==main || !IsWindowVisible(picker) || !GetDlgItem(picker,PICKER_LIST))return;
        auto state=reinterpret_cast<Picker*>(GetWindowLongPtrW(picker,DWLP_USER));
        auto& parts=state->foldout;
        HWND target=driver->part==REPOSITORY?parts.repository:driver->part==BRANCH_PICK?parts.branch:parts.right;
        if(!target || !IsWindowVisible(target) || GetFocus()!=GetDlgItem(picker,QUERY)) {
            std::cerr<<"Foldout target "<<driver->part<<" visible "<<IsWindowVisible(target)
                     <<" focus "<<GetDlgCtrlID(GetFocus())<<std::endl;
            std::exit(222);
        }
        driver->clicked=true;
        SendMessageW(target,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(6,6));
    }
};
bool foldoutClicks(HWND h) {
    for(int target:{IDCANCEL,BRANCH_PICK,REPOSITORY}) {
        Picker picker{BRANCH_PICK,{L"main",L"feature/pins"},0};
        FoldoutDriver driver{target};
        if(!SetPropW(h,L"Test.Foldout",&driver) || !SetTimer(h,94,40,FoldoutDriver::tick))return false;
        auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker);
        KillTimer(h,94);RemovePropW(h,L"Test.Foldout");
        if(answer!=(target==REPOSITORY?REPOSITORY:IDCANCEL) || !driver.clicked ||
           picker.choice!=-1 || picker.foldout.button || desktop.task.valid())return false;
    }
    return true;
}
