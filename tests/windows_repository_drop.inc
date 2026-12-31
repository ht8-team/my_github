struct RepositoryDropDriver {
    enum Step {Plain,NewRoot,Invalid,Cancel,Stale,Recheck,Profile,Apply,Existing} step=Plain;
    std::filesystem::path base=std::filesystem::temp_directory_path()/
        (L"MyGitHub-drop-"+std::to_wstring(GetCurrentProcessId()));
    std::filesystem::path repo=base/L"项目 A",plain=base/L"普通目录",other=base/L"项目 B";
    ULONGLONG deadline=GetTickCount64()+25000;
    bool finished=false;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Repository drop failed at "<<line<<std::endl;std::exit(237);}
    }
    static void sendDrop(HWND h,const std::vector<std::filesystem::path>& input) {
        std::wstring names;
        for(const auto& path:input){names+=path.wstring();names.push_back(0);}
        auto bytes=(names.size()+1)*sizeof(wchar_t);
        auto memory=GlobalAlloc(GHND,sizeof(DROPFILES)+bytes);
        auto files=static_cast<DROPFILES*>(GlobalLock(memory));
        require(files!=nullptr,__LINE__);
        files->pFiles=sizeof(DROPFILES);files->fWide=TRUE;
        std::memcpy(files+1,names.c_str(),bytes);
        GlobalUnlock(memory);
        SendMessageW(h,WM_DROPFILES,reinterpret_cast<WPARAM>(memory),0);
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<RepositoryDropDriver*>(GetPropW(owner,L"RepositoryDropDriver"));
        if(!self)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(GetDlgItem(h,LIB_BROWSE)) {
            auto form=reinterpret_cast<LocalFolder*>(GetWindowLongPtrW(h,DWLP_USER));
            if(!form || form->due || form->inspection.valid())return;
            if(self->step==Plain)require(form->kind=="plain" && text(h,IDOK)==L"初始化…",__LINE__);
            else require(self->step==NewRoot && form->kind=="worktree" &&
                text(h,LIB_PATH)==self->repo.wstring() && text(h,IDOK)==L"添加仓库",__LINE__);
            self->finished=true;send(h,IDCANCEL,BM_CLICK);return;
        }
        if(!GetDlgItem(h,ITEMS))return;
        auto form=reinterpret_cast<RepositoryDrop*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->task.valid() || form->entries.empty())return;
        bool ready=IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE;
        if(self->step==Invalid) {
            require(!ready && form->target==form->paths.size(),__LINE__);
        } else if(self->step==Recheck) {
            require(ready && text(h,INFO).find(L"已变化")!=std::wstring::npos &&
                !form->entries[1].open,__LINE__);
            std::filesystem::rename(self->base/L"moved",self->repo);
        } else {
            require(ready && form->target==1 && form->entries.size()==7 && form->entries[1].add &&
                form->entries[1].path==utfPath(self->repo) && form->entries[2].status==L"重复仓库" &&
                !form->entries[3].add && form->entries[3].open && !form->entries[4].open &&
                !form->entries[5].open && form->entries[6].add && send(h,ITEMS,LB_GETCOUNT)==7,__LINE__);
            if(self->step==Stale) {
                std::filesystem::rename(self->repo,self->base/L"moved");
                self->step=Recheck;send(h,IDOK,BM_CLICK);return;
            }
            if(self->step==Profile) {
                form->owner="another-profile";self->finished=true;
                EndDialog(h,IDOK);return;
            }
            if(self->step==Cancel)require(snapshot(h,L"repository-drop"),__LINE__);
            auto choose=[&](int row) {
                send(h,ITEMS,LB_SETCURSEL,row);
                SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),LPARAM(GetDlgItem(h,ITEMS)));
            };
            choose(6);require(form->target==6 && text(h,INFO).ends_with(L"项目 B"),__LINE__);
            if(self->step==Apply) {
                self->finished=true;send(h,IDOK,BM_CLICK);return;
            }
            require(self->step==Cancel,__LINE__);
            choose(0);require(form->target==6 && text(h,INFO).ends_with(L"项目 B"),__LINE__);
            sendDrop(owner,{self->plain});
        }
        self->finished=true;send(h,IDCANCEL,BM_CLICK);
    }
};
void repositoryDropWindows(HWND h,const auto& settle) {
    using Driver=RepositoryDropDriver;
    Driver d;
    auto check=Driver::require;
    namespace fs=std::filesystem;
    auto library=repoLibrary;
    auto working=desktop.path;
    auto draft=text(h,LOCAL_SUMMARY);
    check(fs::create_directories(d.repo/L"src") && fs::create_directory(d.plain) &&
        mygh::local(utfPath(d.repo),{{"op","init"},{"checked",true}}).at("ok")==true,__LINE__);
    check(fs::create_directory(d.other) && mygh::local(utfPath(d.other),{{"op","init"},{"checked",true}}).at("ok")==true,__LINE__);
    check(SetPropW(h,L"RepositoryDropDriver",&d) && SetTimer(h,111,40,Driver::tick),__LINE__);
    auto active=fs::u8path(working);
    std::vector<fs::path> mixed{d.plain,d.repo/L"src",d.repo,active,active/L"README.md",d.base/L"missing",d.other};
    for(auto step:{Driver::Plain,Driver::NewRoot,Driver::Invalid,Driver::Cancel,Driver::Stale,Driver::Profile,Driver::Apply}) {
        d.step=step;d.finished=false;
        if(step==Driver::Plain)Driver::sendDrop(h,{d.plain});
        else if(step==Driver::NewRoot)Driver::sendDrop(h,{d.repo/L"src"});
        else if(step==Driver::Invalid)Driver::sendDrop(h,{d.plain,active/L"README.md"});
        else Driver::sendDrop(h,mixed);
        check(d.finished && fs::is_empty(d.plain),__LINE__);
        if(step!=Driver::Apply)check(!desktop.task.valid() && repoLibrary==library &&
            desktop.path==working && text(h,LOCAL_SUMMARY)==draft,__LINE__);
    }
    check(settle() && desktop.path==utfPath(d.other) && repoLibrary.lastOpened(desktop.path) &&
        repoLibrary.paths.size()==library.paths.size()+2 && repoLibrary.contains(utfPath(d.repo)) &&
        std::find(repoLibrary.recent.begin(),repoLibrary.recent.end(),utfPath(d.repo))==repoLibrary.recent.end(),__LINE__);
    d.step=Driver::Existing;
    Driver::sendDrop(h,{active});
    check(settle() && desktop.path==working && text(h,LOCAL_SUMMARY)==draft,__LINE__);
    Driver::sendDrop(h,{d.repo/L"src"});
    check(settle() && desktop.path==utfPath(d.repo),__LINE__);
    KillTimer(h,111);RemovePropW(h,L"RepositoryDropDriver");
    desktop.open(h,working);
    check(settle() && desktop.path==working && text(h,LOCAL_SUMMARY)==draft,__LINE__);
    repoLibrary=std::move(library);
    fs::remove_all(d.base);
    std::cout<<"PASS repository drop: Unicode, nested roots, mixed batch, cancellation, changed folders, profile and draft"<<std::endl;
}
