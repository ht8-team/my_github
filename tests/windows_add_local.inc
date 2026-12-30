struct FolderDriver {
    int step=0;
    std::filesystem::path plain=std::filesystem::temp_directory_path()/
        (L"mygh-folder-"+std::to_wstring(GetCurrentProcessId()));
    std::filesystem::path target=std::filesystem::absolute("clean-desktop");
    ULONGLONG deadline=GetTickCount64()+16000;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Add local repository check failed at "<<line<<std::endl;std::exit(232);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<FolderDriver*>(GetPropW(owner,L"FolderDriver"));
        if(!self)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(self->step==8 && GetDlgItem(h,LIB_TITLE) && !GetDlgItem(h,LIB_BROWSE)) {
            require(text(h,LIB_PATH)==self->target.wstring() && GetFocus()==GetDlgItem(h,IDCANCEL),__LINE__);
            ++self->step;send(h,IDOK,BM_CLICK);return;
        }
        if(!GetDlgItem(h,LIB_BROWSE))return;
        auto form=reinterpret_cast<LocalFolder*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->due || form->inspection.valid())return;
        bool ready=IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE;
        auto& step=self->step;
        if(step==0) {
            require(!ready && !form->repair() && GetFocus()==GetDlgItem(h,LIB_PATH),__LINE__);
            set(h,LIB_PATH,L"relative");require(form->path.empty() && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            set(h,LIB_PATH,self->target.wstring());
            form->due=GetTickCount64();form->poll(h);
            require(form->inspection.valid(),__LINE__);
            set(h,LIB_PATH,std::filesystem::absolute("sample-desktop/src").wstring());
            ++step;
        } else if(step==1) {
            require(!ready && form->kind=="nested",__LINE__);
            set(h,LIB_PATH,self->plain.wstring());++step;
        } else if(step==2) {
            require(ready && form->kind=="plain" && snapshot(h,L"repository-plain"),__LINE__);
            set(h,LIB_PATH,L"  \""+self->target.generic_wstring()+L"/\"  ");++step;
        } else if(step==3) {
            require(ready && form->kind=="worktree" && form->path==utfPath(self->target) &&
                snapshot(h,L"repository-add"),__LINE__);
            ++step;send(h,IDCANCEL,BM_CLICK);
        } else if(step==4) {
            require(!ready && form->repair() && form->kind=="unavailable" && !IsWindowVisible(GetDlgItem(h,LIB_RECLONE)) &&
                snapshot(h,L"repository-missing"),__LINE__);
            ++step;send(h,LIB_RETRY,BM_CLICK);
        } else if(step==5) {
            require(!ready && form->kind=="unavailable",__LINE__);
            set(h,LIB_PATH,self->plain.wstring());++step;
        } else if(step==6) {
            require(!ready && form->kind=="plain",__LINE__);
            set(h,LIB_PATH,self->target.wstring());++step;
        } else if(step==7) {
            require(ready && form->kind=="worktree" && snapshot(h,L"repository-locate"),__LINE__);
            ++step;send(h,IDOK,BM_CLICK);
        } else require(false,__LINE__);
    }
};
int localFolderWindows(HWND h) {
    FolderDriver driver;
    auto before=repoLibrary;
    auto working=desktop.path;
    if(!std::filesystem::create_directory(driver.plain) ||
        !SetPropW(h,L"FolderDriver",&driver) || !SetTimer(h,98,40,FolderDriver::tick))return 233;
    SendMessageW(h,WM_COMMAND,LOCAL_OPEN,0);
    if(driver.step!=4 || desktop.task.valid() || working!=desktop.path || before!=repoLibrary)return 234;
    auto previous=utfPath(driver.plain/L"desktop-notes");
    repoLibrary.remember(previous,Json::object());repoLibrary.aliases[previous]="Desktop Notes";
    desktop.open(h,previous);
    for(int i=0;i<500 && desktop.task.valid();++i){pumpFixturePaint();Sleep(10);desktop.poll(h);}
    if(driver.step!=8 || desktop.task.valid() || desktop.path!=utfPath(driver.target) ||
        repoLibrary.contains(previous) || text(h,REPOSITORY)!=L"Desktop Notes" ||
        !std::filesystem::is_empty(driver.plain) || !std::filesystem::remove(driver.plain))return 235;
    set(h,LOCAL_SUMMARY,L"保留当前工作区草稿");
    auto draft=desktop.draftKey;
    SendMessageW(h,WM_COMMAND,LIB_REMOVE,0);
    KillTimer(h,98);RemovePropW(h,L"FolderDriver");
    if(driver.step!=9 || localMode || !desktop.messages.contains(draft) ||
       desktop.messages.at(draft).title!=L"保留当前工作区草稿" ||
       !std::filesystem::exists(driver.target/L"README.md") || repoLibrary.contains(utfPath(driver.target)))return 236;
    repoLibrary=std::move(before);
    return 0;
}
