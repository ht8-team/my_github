struct LibraryDriver {
    int step=0;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<LibraryDriver*>(GetPropW(owner,L"LibraryDriver"));
        if(!driver)return;
        if(GetTickCount64()>driver->deadline)std::exit(225);
        auto h=pickerTestPopup(owner);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(GetDlgItem(h,PICKER_LIST) && !driver->step) {
            if(!snapshot(owner,L"foldout-repositories"))std::exit(226);
            set(h,QUERY,L"labs/desktop");
            if(send(h,PICKER_LIST,LB_GETCOUNT)!=1)std::exit(226);
            SetFocus(GetDlgItem(h,PICKER_LIST));
            ++driver->step;send(h,PICKER_LIST,WM_KEYDOWN,VK_F2);
        } else if(GetDlgItem(h,LIB_NAME) && driver->step==1) {
            if(text(h,LIB_NAME)!=L"desktop" || IsWindowEnabled(GetDlgItem(h,IDOK)))std::exit(227);
            set(h,LIB_NAME,L"   ");
            if(IsWindowEnabled(GetDlgItem(h,IDOK)))std::exit(228);
            set(h,LIB_NAME,L"Desktop Preview");
            if(!IsWindowEnabled(GetDlgItem(h,IDOK)) || !snapshot(h,L"repository-alias"))std::exit(229);
            ++driver->step;send(h,IDOK,BM_CLICK);
        } else if(GetDlgItem(h,PICKER_LIST) && driver->step==2) {
            set(h,QUERY,L"clean-desktop");
            if(send(h,PICKER_LIST,LB_GETCOUNT)!=1)std::exit(226);
            SetFocus(GetDlgItem(h,PICKER_LIST));
            send(h,PICKER_LIST,WM_KEYDOWN,VK_DELETE);
        } else if(GetDlgItem(h,PICKER_LIST) && driver->step==4) {
            set(h,QUERY,L"archive");
            SetFocus(GetDlgItem(h,PICKER_LIST));
            BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
            if(!GetKeyboardState(saved) || !SetKeyboardState(keys))std::exit(226);
            ++driver->step;send(h,PICKER_LIST,WM_KEYDOWN,'C');
            if(!SetKeyboardState(saved))std::exit(226);
        } else if(GetDlgItem(h,LIB_PATH) && driver->step>=2) {
            if(GetFocus()!=GetDlgItem(h,IDCANCEL) || text(h,LIB_PATH)!=L"clean-desktop")std::exit(230);
            if(driver->step==2 && !snapshot(h,L"repository-remove"))std::exit(231);
            int id=driver->step==2?IDCANCEL:IDOK;
            ++driver->step;send(h,id,BM_CLICK);
        }
    }
};
bool libraryWindows(HWND h) {
    LibraryDriver driver;
    if(!SetPropW(h,L"LibraryDriver",&driver) || !SetTimer(h,96,40,LibraryDriver::tick))return false;
    auto path=desktop.path;
    std::string target="C:\\Dev\\archive\\desktop";
    pickLocal(h,REPOSITORY);
    if(driver.step!=2 || repositoryTitle(target)!=L"Desktop Preview" || desktop.path!=path)return false;
    auto menu=RepositoryMenu{target}.build();
    bool ok=GetMenuState(menu,LIB_RESET,MF_BYCOMMAND)!=UINT(-1) && !(GetMenuState(menu,LIB_WEB,MF_BYCOMMAND)&MF_GRAYED);
    DestroyMenu(menu);
    menu=RepositoryMenu{"C:\\Dev\\offline"}.build();
    ok=ok && (GetMenuState(menu,LIB_WEB,MF_BYCOMMAND)&MF_GRAYED);
    DestroyMenu(menu);
    if(!ok)return false;
    Picker picker{REPOSITORY,{L"D:\\Code\\desktop",wide(target),L"C:\\Dev\\offline"},0};
    auto original=desktop.origin;
    desktop.origin["ahead"]=3;desktop.origin["behind"]=1;
    auto chooser=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker);
    if(!chooser || !snapshot(chooser,L"repositories-alias"))return false;
    desktop.origin=std::move(original);
    set(chooser,QUERY,L"desk");
    if(send(chooser,PICKER_LIST,LB_GETCOUNT)!=2 || !snapshot(chooser,L"repositories-filter"))return false;
    for(auto term:{L"preview",L"labs/desktop",L"archive"}) {
        set(chooser,QUERY,term);
        if(picker.selectedRow(chooser)!=1 || send(chooser,PICKER_LIST,LB_GETCOUNT)!=1)return false;
    }
    send(chooser,QUERY,WM_KEYDOWN,VK_F1);
    if(!picker.repoTips.visible || picker.repoTips.content.find(wide(target))==std::wstring::npos)return false;
    set(chooser,QUERY,L"no-results");
    if(picker.repoTips.visible || !snapshot(chooser,L"repositories-empty"))return false;
    DestroyWindow(chooser);
    auto before=repoLibrary.paths;
    repoLibrary.rememberLocation("D:\\Code\\desktop");
    repositoryCommand(h,LIB_CLEAR,path);
    if(!repoLibrary.locations.empty() || !repoLibrary.recent.empty() || repoLibrary.paths!=before || !repoLibrary.aliases.contains(target))return false;
    repositoryCommand(h,LIB_RESET,target);
    if(repositoryTitle(target)!=L"desktop")return false;
    repoLibrary.remember("clean-desktop",Json::object());
    pickLocal(h,REPOSITORY);
    if(driver.step!=3 || !repoLibrary.contains("clean-desktop"))return false;
    repositoryCommand(h,LIB_REMOVE,"clean-desktop");
    if(driver.step!=4)return false;
    pickLocal(h,REPOSITORY);
    KillTimer(h,96);RemovePropW(h,L"LibraryDriver");
    if(driver.step!=5 || !Reader::acquireClipboard(h))return false;
    auto data=GetClipboardData(CF_UNICODETEXT);
    auto copied=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
    bool correct=copied && wide(target)==copied;
    if(copied)GlobalUnlock(data);
    EmptyClipboard();CloseClipboard();
    return correct && !repoLibrary.contains("clean-desktop") && desktop.path==path &&
        localMode && std::filesystem::is_directory("clean-desktop/.git");
}
