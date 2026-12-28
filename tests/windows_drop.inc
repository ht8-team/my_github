struct DropDriver {
    bool series=false,seen=false;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<DropDriver*>(GetPropW(owner,L"DropDriver"));
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!self || self->seen || !dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(self->series) {
            if(text(dlg,HEADING)!=L"拣选到  stable" || !text(dlg,INFO).starts_with(L"保留当前") ||
               send(dlg,SERIES_LIST,LB_GETCOUNT)!=2 || !snapshot(dlg,L"drop-confirm"))std::exit(347);
            set(dlg,AUTHOR_NAME,L"Review Fixture");set(dlg,AUTHOR_EMAIL,L"review@example.invalid");
        } else if(text(dlg,HEADING)!=L"拣选到  main" || !text(dlg,INFO).starts_with(L"将在当前分支") ||
                  !text(dlg,ROUTE_TITLE).starts_with(L"incoming") || !snapshot(dlg,L"drop-incoming"))std::exit(348);
        self->seen=true;
        send(dlg,self->series?IDOK:IDCANCEL,BM_CLICK);
    }
};
bool dropWindows(HWND h,bool night,const auto& settle) {
    auto fail=[&](int line) {
        std::cerr<<"Branch drop failed at "<<line<<" mode "<<int(historyDrag.mode)<<" over "<<historyDrag.over
            <<" top "<<historyDrag.top<<" status "<<toUtf8(text(h,STATUS))<<std::endl;return false;
    };
    std::string folder=night?"drop-dark":"drop-light";
    desktop.open(h,folder);
    if(!settle() || localLog)return fail(__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || rows.size()!=4 || historyDrag.allowed() || !historyDrag.canPick())return fail(__LINE__);
    auto original=desktop.version,prior=desktop.branchTips;
    auto item=GetDlgItem(h,ITEMS);
    auto point=[&](HWND window,int x,int y) {
        POINT p{px(h,x),px(h,y)};
        MapWindowPoints(window,item,&p,1);
        return MAKELPARAM(p.x,p.y);
    };
    auto open=[&] {
        send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON,point(item,48,20));
        send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(item,48,57));
        if(historyDrag.slot!=-1 || historyDrag.target!=-1)return false;
        send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(GetDlgItem(h,BRANCH_PICK),40,15));
        return GetCapture()==item && historyDrag.panel && IsWindowVisible(historyDrag.panel) && historyDrag.over<0;
    };
    auto drop=[&](bool series,LPARAM where) {
        DropDriver driver{series};
        if(!SetPropW(h,L"DropDriver",&driver) || !SetTimer(h,95,40,DropDriver::tick))return false;
        send(h,ITEMS,WM_LBUTTONUP,0,where);
        bool done=settle();
        KillTimer(h,95);RemovePropW(h,L"DropDriver");
        return done && driver.seen && !historyDrag.panel && GetCapture()!=item && desktop.version==original;
    };
    if(!open() || !snapshot(h,L"drop-branches"))return fail(__LINE__);
    send(h,ITEMS,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA));
    if(historyDrag.top!=3)return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    if(historyDrag.active() || GetCapture()==item || historyDrag.panel || !open())return fail(__LINE__);
    ReleaseCapture();
    if(historyDrag.panel || historyDrag.active() || !open())return fail(__LINE__);
    send(h,ITEMS,WM_LBUTTONUP,0,point(historyDrag.panel,50,20));
    if(desktop.task.valid() || historyDrag.panel || historyDrag.active())return fail(__LINE__);
    desktop.compareHistory(h,"incoming",true,false);
    if(!settle() || rows.size()!=1 || !localView.incoming || !open())return fail(__LINE__);
    for(const auto& d:historyDrag.destinations)if(d.at("name")=="incoming")return fail(__LINE__);
    auto here=point(historyDrag.panel,80,63);
    send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,here);
    if(historyDrag.over!=0 || historyDrag.destinations.at(0).at("name")!="main" ||
       !snapshot(h,L"drop-current") || !drop(false,here) || desktop.branchTips!=prior)return fail(__LINE__);
    desktop.compareHistory(h,"",false,false);
    if(!settle() || !historyClick(h,2,MK_CONTROL) || !settle() ||
       localView.commits.rows!=std::set<int>{0,2} || !open())return fail(__LINE__);
    int index=-1;
    for(int i=0;i<int(historyDrag.destinations.size());++i) {
        auto name=historyDrag.destinations.at(i).at("name");
        if(name=="main")return fail(__LINE__);
        if(name=="stable")index=i;
    }
    if(index<0)return fail(__LINE__);
    while(index>=historyDrag.top+historyDrag.visible) {
        int previous=historyDrag.top;
        send(h,ITEMS,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA));
        if(historyDrag.top<=previous)return fail(__LINE__);
    }
    auto stable=point(historyDrag.panel,80,63+(index-historyDrag.top)*34);
    send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,stable);
    if(historyDrag.over!=index || !snapshot(h,L"drop-target") || !drop(true,stable))return fail(__LINE__);
    auto state=mygh::local(folder,{{"op","changes"}});
    if(state.at("version")!=original || !state.at("rows").empty() ||
       state.at("branchTips").at("stable")==prior.at("stable"))return fail(__LINE__);
    return true;
}
