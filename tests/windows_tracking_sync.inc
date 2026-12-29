// Inspect the genuine modal opened by the main command handler. Cancel before
// starting any network activity, then check the draft and the on-disk index.
struct TrackingSyncDriver {
    bool push,seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Tracking sync check failed at "<<line<<std::endl;std::exit(423);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<TrackingSyncDriver*>(GetPropW(owner,L"TrackingSync"));
        if(!self)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,SYNC_FROM))return;
        auto job=reinterpret_cast<GitJob*>(GetWindowLongPtrW(h,DWLP_USER));
        require(job && job->path==desktop.path && job->query.at("version")==desktop.version &&
            job->query.at("originBranch")=="trunk" && job->query.at("op")==(self->push?"push":"pull") &&
            !job->task.valid() && job->account.at("id")=="101",__LINE__);
        require(text(h,HEADING)==L"octo-lab/orbit" && text(h,ROUTE_TITLE).find(L"SOCKS5")!=std::wstring::npos,__LINE__);
        require(text(h,SYNC_FROM)==(self->push?L"local":L"origin/trunk") &&
            text(h,SYNC_TO)==(self->push?L"origin/trunk":L"local") &&
            text(h,SYNC_HEAD)==wide(desktop.version.value("head","")),__LINE__);
        require((GetWindowLongPtrW(GetDlgItem(h,SYNC_TO),GWL_STYLE)&ES_READONLY) &&
            LOWORD(SendMessageW(h,DM_GETDEFID,0,0))==IDCANCEL,__LINE__);
        require(snapshot(h,self->push?L"sync-push-target":L"sync-pull-target"),__LINE__);
        self->seen=true;send(h,IDCANCEL,BM_CLICK);
    }
};
void trackingSyncWindows(HWND h,bool night,const auto& settle) {
    auto check=TrackingSyncDriver::require;
    auto path=utfPath(std::filesystem::absolute(night?L"projects-dark":L"projects-light")/L"orbit");
    desktop.open(h,path);
    check(settle() && desktop.path==path && desktop.syncAction()==MERGE_ORIGIN && selected==0,__LINE__);
    check(desktop.syncBranch()=="trunk" && localView.syncTitle==L"origin/trunk" &&
        desktop.origin.at("ahead")==2 && desktop.origin.at("behind")==1 && pullCompareUrl().empty(),__LINE__);
    PullPreview preview;
    check(preview.source=="trunk" && preview.targets==std::vector<std::string>{"local"},__LINE__);
    auto before=desktop.version;
    auto count=jobs.size();
    set(h,LOCAL_SUMMARY,L"保留本地草稿");
    for(bool push:{true,false}) {
        TrackingSyncDriver driver{push};
        check(SetPropW(h,L"TrackingSync",&driver) && SetTimer(h,187,40,TrackingSyncDriver::tick),__LINE__);
        SendMessageW(h,WM_COMMAND,push?GIT_PUSH:GIT_PULL,0);
        KillTimer(h,187);RemovePropW(h,L"TrackingSync");
        check(driver.seen && !desktop.task.valid() && jobs.size()==count && desktop.version==before &&
            selected==0 && text(h,LOCAL_SUMMARY)==L"保留本地草稿",__LINE__);
    }
    check(mygh::local(path,{{"op","changes"}}).at("version")==before,__LINE__);
    std::cout<<"PASS tracked sync: toolbar, PR targets, push and pull confirmation, cancellation and draft"<<std::endl;
}
