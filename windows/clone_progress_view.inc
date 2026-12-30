void CloneProgress::begin(HWND h,const GitJob& source,int owner,std::optional<CloneRecovery> repair) {
    recovery=std::move(repair);
    profile=owner;closing=false;focus=GetFocus();
    job=std::make_unique<GitJob>();
    job->result=Json::object();
    job->account=source.account;job->path=source.path;job->query=source.query;
    listTips.clear();
    for(auto item=GetWindow(h,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT))
        ShowWindow(item,SW_HIDE);
    launch(h);
}

void CloneProgress::launch(HWND h) {
    // A retry retains the exact same identity and destination. The transport
    // checks the path again before creating a temporary checkout.
    if(recovery && !recovery->accepts(*job)) {
        finish(h,false);set(h,STATUS,L"账号、代理或仓库记录已变化，请重新选择。");return;
    }
    auto& p=job->progress;
    p.cancel=false;p.bytes=0;p.objects=0;p.received=0;p.indexed=0;p.files=0;p.checkedOut=0;
    job->result=Json::object();message.clear();percent=-1;
    try {
#ifdef MYGH_SCREEN_FIXTURE
        if(simulate){response=std::promise<Json>{};job->task=response.get_future();}
        else
#endif
        job->task=std::async(std::launch::async,[work=job.get()] {
            return mygh::remote(work->path,work->account,work->query,work->progress);
        });
    } catch(const std::exception&) {job->result={{"ok",false},{"error","无法启动克隆任务，请稍后重试。"}};}
    enabled(h,CLONE_CANCEL,true);
    layout(h);update(h);SetFocus(GetDlgItem(h,CLONE_CANCEL));
}

void CloneProgress::layout(HWND h) const {
    titleBar.layout(h);
    RECT r{};GetClientRect(h,&r);
    auto u=[&](int n){return px(h,n);};
    int center=r.right/2,y=r.bottom*2/5;
    auto place=[&](int id,int x,int top,int width,int height) {
        auto item=GetDlgItem(h,id);
        MoveWindow(item,x,top,width,height,FALSE);ShowWindow(item,SW_SHOWNA);
    };
    send(h,CLONE_DETAILS,WM_SETFONT,(WPARAM)uiFonts(h).bodyFont);
    place(CLONE_DETAILS,center-u(288),y+u(15),u(576),u(46));
    set(h,CLONE_CANCEL,failed()?L"返回":L"取消克隆");
    place(CLONE_CANCEL,center-u(failed()?101:48),y+u(72),u(96),u(32));
    if(failed())place(CLONE_RETRY,center+u(5),y+u(72),u(96),u(32));
    else ShowWindow(GetDlgItem(h,CLONE_RETRY),SW_HIDE);
    InvalidateRect(h,nullptr,TRUE);
}

void CloneProgress::update(HWND h) {
    auto& p=job->progress;
    auto total=p.objects.load(),received=p.received.load(),indexed=p.indexed.load();
    auto files=p.files.load(),done=p.checkedOut.load();
    int progress=-1;
    std::wstring value;
    auto report=[&](const wchar_t* stage,size_t completed,size_t count) {
        progress=int(std::min<double>(100,100.0*completed/count));
        value=std::wstring(stage)+L"    "+std::to_wstring(completed)+L" / "+std::to_wstring(count)+
            L"    ·    "+std::to_wstring(progress)+L"%";
    };
    if(failed())value=wide(job->result.value("error","克隆未完成，请重试。"));
    else if(p.cancel)value=L"正在取消克隆并清理临时目录…";
    else if(files)report(L"检出文件",done,files);
    else if(total && received==total && indexed<total)report(L"索引对象",indexed,total);
    else if(total)report(L"接收对象",received,total);
    else value=p.bytes?L"正在接收仓库数据…":L"正在连接 github.com…";
    if(!failed() && !p.cancel && p.bytes && !files)
        value+=L"    ·    "+std::to_wstring((p.bytes.load()+1023)/1024)+L" KiB";
    bool changed=message!=value;
    if(changed){message=value;set(h,CLONE_DETAILS,message);}
    if(progress!=percent || (progress<0 && (changed || (!failed() && !p.cancel)))) {
        percent=progress;
        RECT r{};GetClientRect(h,&r);
        int y=r.bottom*2/5;
        RECT track{r.right/2-px(h,280),y,r.right/2+px(h,280),y+px(h,6)};
        InvalidateRect(h,&track,TRUE);
    }
}

void CloneProgress::draw(HWND h,HDC dc,RECT r) const {
    auto u=[&](int n){return px(h,n);};
    int center=r.right/2,y=r.bottom*2/5,left=center-u(280);
    auto name=wide(job->query.value("repo",""));
    int top=titleBar.visible()?u(28):0;
    fill(dc,{0,top,r.right,top+u(50)},toolbar);
    glyph(dc,REPOSITORY,u(17),top+u(15),u(20),white);
    label(dc,{u(48),top,center,top+u(50)},name,uiFonts(h).compactBold,white);
    label(dc,{center,top,r.right-u(19),top+u(50)},job->route(),uiFonts(h).bodyFont,white,DT_RIGHT);
    auto title=std::wstring(failed()?L"克隆失败":L"正在克隆 ")+
        (failed()?std::wstring():name.substr(name.find(L'/')+1));
    int width=std::min(u(512),labelWidth(dc,title,uiFonts(h).cloneFont));
    int x=center-(width+u(44))/2;
    glyph(dc,GIT_CLONE,x,y-u(56),u(32),failed()?(dark?RGB(255,123,114):RGB(175,34,43)):muted);
    label(dc,{x+u(44),y-u(65),center+u(280),y-u(17)},title,uiFonts(h).cloneFont,ink);
    RECT track{left,y,center+u(280),y+u(6)};
    fill(dc,track,border());
    if(!failed() && !job->progress.cancel) {
        if(percent>=0)track.right=left+MulDiv(track.right-left,percent,100);
        else {
            int tick=int(GetTickCount64()/7%880);
            track.left=left+u(tick>440?880-tick:tick);track.right=track.left+u(120);
        }
        fill(dc,track,blue);
    }
    fill(dc,{0,r.bottom-u(32),r.right,r.bottom},canvas);
    label(dc,{u(16),r.bottom-u(32),r.right-u(16),r.bottom},wide(job->path),uiFonts(h).smallFont,muted,DT_PATH_ELLIPSIS);
}

void CloneProgress::poll(HWND h) {
    if(!job->task.valid())return;
    if(job->task.wait_for(0s)!=std::future_status::ready){update(h);return;}
    try {job->result=job->task.get();}
    catch(const std::exception&) {job->result={{"ok",false},{"error","无法完成克隆，请检查本地路径和网络。"}};}
    bool ok=job->result.value("ok",false);
    if(ok || job->progress.cancel || closing){finish(h,ok);return;}
    layout(h);update(h);SetFocus(GetDlgItem(h,CLONE_RETRY));
}
void CloneProgress::stop(HWND h,bool close) {
    closing|=close;
    if(!job->task.valid()){finish(h,false);return;}
    job->progress.cancel=true;enabled(h,CLONE_CANCEL,false);update(h);
}
void CloneProgress::finish(HWND h,bool success) {
    auto completed=std::move(job);
    auto repair=std::exchange(recovery,std::nullopt);
    if(closing){EndDialog(h,0);return;}
    for(int id:{CLONE_DETAILS,CLONE_CANCEL,CLONE_RETRY})ShowWindow(GetDlgItem(h,id),SW_HIDE);
    arrange(h);
    if(focus && IsWindowVisible(focus) && IsWindowEnabled(focus))SetFocus(focus);
    if(!success)return;
    if(repair) {
        if(profile!=selected || !repair->accepts(*completed) || desktop.task.valid()) {
            set(h,STATUS,L"已克隆到 "+wide(completed->path)+L"，当前档案或仓库记录已变化，未切换工作区。");return;
        }
        desktop.recloned=std::move(repair);
    }
    if(profile!=selected){remember(h);selectAccount(h,profile);}
    desktop.notice=L"克隆完成    ·    "+wide(completed->query.value("repo",""));
    desktop.open(h,completed->path,true);
}
