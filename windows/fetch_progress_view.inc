bool FetchProgress::current() const {
    return visible() && localMode && desktop.path==job->path && recentOwner()==owner &&
        desktop.origin.value("repo","")==job->query.at("repo").get_ref<const std::string&>();
}
void FetchProgress::controls(HWND h) const {
    enabled(h,RELOAD,false);
    enabled(h,SYNC_MORE,job->progress.fetchPhase==Phase::Download);
}
void FetchProgress::begin(HWND h,const GitJob& source) {
    if(job)return;
    ++desktop.revision;
    syncPanel.close(false);
    fetchNotice.dismiss(h);
    owner=recentOwner();retired=false;
    previousTarget=desktop.syncBranch();
    previousTip=desktop.trackingTips.value("origin/"+previousTarget,"");
    job=std::make_unique<GitJob>();
    job->path=source.path;job->account=source.account;job->query=source.query;
    try {
#ifdef MYGH_SCREEN_FIXTURE
        if(simulate){response=std::promise<Json>{};job->task=response.get_future();}
        else
#endif
        job->task=std::async(std::launch::async,[work=job.get()] {
            auto result=mygh::remote(work->path,work->account,work->query,work->progress);
            if(result.value("ok",false))result["status"]=mygh::local(work->path,{{"op","syncStatus"}});
            return result;
        });
    } catch(const std::exception&) {
        job.reset();set(h,STATUS,L"无法启动抓取，请稍后重试");return;
    }
    set(h,SYNC_MORE,L"取消抓取");
    set(h,STATUS,L"正在抓取 "+wide(job->query.value("repo",""))+L"    ·    "+job->route());
    if(GetFocus()==GetDlgItem(h,RELOAD))SetFocus(GetDlgItem(h,SYNC_MORE));
    bool layout=!localView.syncMenu;
    update(h);
    if(layout)arrange(h);
}
void FetchProgress::stop(HWND h) {
    job->progress.stopFetch();
    update(h);
}
void retireFetch(HWND h) {
    fetchNotice.dismiss(h);
    if(!fetching.visible())return;
    fetching.retired=true;
    fetching.job->progress.stopFetch();
    set(h,SYNC_MORE,L"更多同步操作");
    if(localMode){desktop.syncLabel(h);desktop.controls(h);}
}
void FetchProgress::update(HWND h) {
    const auto& p=job->progress;
    auto phase=p.fetchPhase.load();
    auto total=p.objects.load(),received=p.received.load(),indexed=p.indexed.load();
    auto bytes=p.bytes.load();
    percent=-1;
    title=L"正在抓取 origin";
    if(phase==Phase::Stopping){title=L"正在取消抓取";detail=L"等待传输停止…";}
    else if(phase==Phase::Updating)detail=L"正在更新跟踪分支…";
    else if(total && (received<total || indexed<total)) {
        bool indexing=received>=total;
        auto count=indexing?indexed:received;
        percent=int(100ULL*count/total);
        detail=(indexing?L"索引对象  ":L"接收对象  ")+displayCount(count)+L" / "+displayCount(total);
    } else if(total)detail=L"正在核对 origin…";
    else if(bytes)detail=L"已传输  "+displayCount((bytes+1023)/1024)+L" KiB";
    else detail=L"正在连接 github.com…";
    localView.syncMenu=true;
    auto name=title+L"    "+detail;
    if(text(h,RELOAD)!=name)set(h,RELOAD,name);
    controls(h);
    InvalidateRect(GetDlgItem(h,RELOAD),nullptr,FALSE);
}
void FetchProgress::draw(HWND h,HDC dc,RECT r,int id,bool hit,bool hot,bool disabled) const {
    auto u=[&](int n){return px(h,n);};
    auto mid=int(r.bottom/2);
    auto line=RGB(67,74,83);
    fill(dc,r,!disabled && hit?RGB(20,24,29):!disabled && hot?RGB(52,60,70):toolbar);
    fill(dc,{r.right-1,0,r.right,r.bottom},line);
    if(id==SYNC_MORE) {
        glyph(dc,DIFF_CLOSE,r.right/2-u(8),mid-u(8),u(16),disabled?RGB(130,140,153):white);
        return;
    }
    fill(dc,{0,0,1,r.bottom},line);
    label(dc,{u(36),u(5),r.right-u(6),mid+u(2)},title,uiFonts(h).compactBold,white);
    label(dc,{u(36),mid-u(2),r.right-u(6),r.bottom-u(5)},detail,uiFonts(h).smallFont,RGB(195,205,217));
    auto tint=RGB(95,178,255);
    if(percent>=0)fill(dc,{1,r.bottom-u(2),1+(r.right-2)*percent/100,r.bottom},tint);
    Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Pen arc(rgb(tint),float(u(2)));
    arc.SetStartCap(Gdiplus::LineCapRound);arc.SetEndCap(Gdiplus::LineCapRound);
    g.DrawArc(&arc,u(11),mid-u(7),u(14),u(14),int((GetTickCount64()/4)%360),254);
}
void FetchProgress::poll(HWND h) {
    if(!job || !IsWindowEnabled(h))return;
    if(visible() && !current())retireFetch(h);
    if(job->task.wait_for(0s)!=std::future_status::ready || (visible() && desktop.task.valid())) {
        if(visible())update(h);
        return;
    }
    Json result;
    try {result=job->task.get();}
    catch(const std::exception&){result={{"ok",false},{"error","无法读取抓取结果，请刷新后核对"}};}
    bool stopped=job->progress.fetchPhase==Phase::Stopping;
    bool updating=job->progress.fetchPhase==Phase::Updating;
    job.reset();
    if(retired)return;
    set(h,SYNC_MORE,L"更多同步操作");
    auto message=stopped?std::wstring(L"已取消抓取"):result.value("ok",false)?
        L"抓取完成    ·    "+wide(desktop.origin.value("repo","")):wide(result.value("error","抓取失败"));
    const auto& status=result["status"];
    bool refresh=updating && !result.value("ok",false);
    if(result.value("ok",false)) {
        // Recalculate history markers and comparisons if origin moved. On
        // the Changes tab keep the patch, selections and draft untouched.
        if(!status.contains("version") || status.at("version")!=desktop.version ||
           status.at("origin").value("repo","")!=desktop.origin.value("repo",""))refresh=true;
        else {
            refresh=localLog && status.at("trackingTips")!=desktop.trackingTips;
            desktop.updateSyncStatus(h,status);
            auto tip=desktop.trackingTips.value("origin/"+previousTarget,"");
            fetchNotice.show(h,result,previousTarget==desktop.syncBranch() && !tip.empty() && previousTip!=tip);
        }
    } else if(!stopped)fetchNotice.show(h,result,false);
    desktop.syncLabel(h);desktop.controls(h);arrange(h);
    if(fetchNotice.visible())NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,GetDlgItem(h,FETCH_NOTICE),OBJID_CLIENT,CHILDID_SELF);
    if(refresh) {
        desktop.notice=message;
        desktop.start(h,localLog?localView.historyRequest():Json{{"op","changes"}},localLog);
    } else set(h,STATUS,message);
}
