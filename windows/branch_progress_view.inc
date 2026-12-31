mygh::CheckoutProgress BranchProgress::begin(HWND h,const Json& request) {
    auto op=request.value("op","");
    if(refreshing && op=="changes") {
        set(h,STATUS,title+L"    ·    "+target);
        return {};
    }
    if(!localMode)return {};
    bool direct=op=="checkout" || op=="checkoutCommit" || op=="createBranch";
    bool pick=op=="replay" && request.value("action","")=="pick" && request.value("switch",true);
    bool undo=op=="undoPick";
    if(!direct && !pick && !undo)return {};
    auto name=request.value(undo?"source":"target","");
    if(name.empty() || (!direct && name==desktop.version.value("branch","")))return {};
    commit=op=="checkoutCommit";
    expected=name;
    target=wide(commit?name.substr(0,8):name);
    original=text(h,BRANCH_PICK);
    auto focused=GetFocus();
    restoreFocus=restoreFocus || focused==GetDlgItem(h,BRANCH_PICK) || focused==GetDlgItem(h,BRANCH_BADGE);
    animate=TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
    feed=std::make_shared<Feed>();
    // A pick may fail or finish without switching. Leave its own UI in
    // place until the core actually enters the checkout.
    feed->latest.started=direct;
    if(direct)tick(h);
    return [state=feed
#ifdef MYGH_SCREEN_FIXTURE
        ,observe=probe
#endif
    ](Phase phase,size_t done,size_t total) {
        {
            std::lock_guard lock(state->guard);
            state->latest={phase,done,total,true};
        }
#ifdef MYGH_SCREEN_FIXTURE
        if(observe)observe(phase,done,total);
#endif
    };
}
void BranchProgress::tick(HWND h) {
    if(!feed || !localMode)return;
    Snapshot update;
    {
        std::lock_guard lock(feed->guard);
        update=feed->latest;
    }
    if(!update.started)return;
    std::wstring next;
    int value=-1;
    if(refreshing)next=successful?L"正在刷新仓库":L"正在核对工作区";
    else {
        switch(update.phase) {
        case Phase::Checking:next=commit?L"正在检查提交":L"正在检查分支";break;
        case Phase::Stashing:next=L"正在搁置更改";break;
        case Phase::CheckingOut:next=commit?L"正在检出提交":L"正在切换分支";break;
        case Phase::UpdatingHead:next=L"正在更新 HEAD";break;
        case Phase::Lfs:next=L"正在恢复 LFS 文件";break;
        case Phase::Restoring:next=L"正在恢复工作区";break;
        }
        if((update.phase==Phase::CheckingOut || update.phase==Phase::Restoring) && update.total) {
            value=update.done>=update.total?100:std::min(99,int(100.0*update.done/update.total+0.5));
            next+=L"  "+std::to_wstring(value)+L"%";
        }
    }
    auto button=GetDlgItem(h,BRANCH_PICK);
    bool first=title.empty(),changed=title!=next;
    if(changed) {
        title=std::move(next);percent=value;
        if(first){pullBadge::clearTip(button);layoutBranchBadge(h);}
        set(h,BRANCH_PICK,title+L"    "+target);
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,button,OBJID_CLIENT,CHILDID_SELF);
    }
    if(changed || (value>=0 && (lastDone!=update.done || lastTotal!=update.total))) {
        lastDone=update.done;lastTotal=update.total;
        auto name=title+L"    "+target;
        if(value>=0)name+=L"    ·    "+displayCount(update.done)+L" / "+displayCount(update.total);
        set(h,STATUS,name);
    }
    if(changed || animate)InvalidateRect(button,nullptr,FALSE);
}
void BranchProgress::clear(HWND h,bool restore) {
    bool wasVisible=visible();
    tracking=false;
    pullBadge::clearTip(GetDlgItem(h,BRANCH_PICK));
    feed.reset();target.clear();title.clear();expected.clear();
    refreshing=successful=commit=false;percent=-1;
    if(wasVisible && restore) {
        set(h,BRANCH_PICK,original);
        layoutBranchBadge(h);
        InvalidateRect(GetDlgItem(h,BRANCH_PICK),nullptr,FALSE);
    }
    original.clear();
}
// A disabled branch button routes its mouse messages to the parent.
void BranchProgress::hover(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(!visible())return;
    auto item=GetDlgItem(h,BRANCH_PICK);
    POINT point{short(LOWORD(l)),short(HIWORD(l))};
    MapWindowPoints(h,item,&point,1);
    RECT box{};GetClientRect(item,&box);
    if(msg==WM_MOUSELEAVE || !PtInRect(&box,point) || (w&(MK_LBUTTON|MK_RBUTTON)) || GetCapture()) {
        tracking=false;
        pullBadge::clearTip(item);
    } else if(!tracking) {
        TRACKMOUSEEVENT request{sizeof request,TME_HOVER|TME_LEAVE,h,450};
        tracking=TrackMouseEvent(&request)!=FALSE;
    } else if(msg==WM_MOUSEHOVER) {
        listTips.clear();listTips.list=item;
        listTips.show(item,-1,{px(h,16),box.bottom},wide(expected));
    }
}
void BranchProgress::focus(HWND h) {
    if(!restoreFocus || feed || desktop.busy())return;
    restoreFocus=false;
    auto current=GetFocus();
    if(localMode && IsWindowEnabled(h) && GetActiveWindow()==h &&
       (!current || current==h || current==GetDlgItem(h,BRANCH_BADGE)))SetFocus(GetDlgItem(h,BRANCH_PICK));
}
void BranchProgress::complete(HWND h,Json& result,std::wstring& notice) {
    if(!feed)return;
    if(result.value("chooseStrategy",false) || result.contains("branchWorktree")) {
        clear(h,true);return;
    }
    if(!refreshing) {
        // Read the final snapshot even for a fast switch between timer ticks.
        refreshing=true;
        successful=result.value("ok",false) && !result.contains("warning");
        tick(h);
        if(!visible())clear(h,false);
        return;
    }
    if(!result.value("ok",false)) {
        clear(h,false);
        clearBranchPulls();
        layoutBranchBadge(h);
        set(h,BRANCH_PICK,L"待刷新");
        result["error"]="无法核对当前分支，请按 F5 刷新。"+result.value("error","");
        return;
    }
    const auto& actual=result.at("version");
    if(successful) {
        bool matches=commit==actual.value("detached",false) && expected==actual.value(commit?"head":"branch","");
        if(!matches)notice=L"检出后仓库状态已变化，请核对当前分支和提交。";
        else if(notice.empty())notice=(commit?L"已检出提交  ":L"已切换到  ")+target;
    }
    // render() will supply the refreshed branch label and PR badge.
    clear(h,false);
}
void BranchProgress::draw(HWND h,HDC dc,RECT r) const {
    auto u=[&](int n){return px(h,n);};
    int mid=r.bottom/2;
    auto tint=RGB(111,190,255);
    fill(dc,r,toolbar);
    fill(dc,{0,0,1,r.bottom},RGB(67,74,83));
    int right=r.right-u(10);
    const auto& fonts=uiFonts(h);
    auto description=title;
    if(percent>=0 && labelWidth(dc,description,fonts.smallFont)>right-u(36))
        description=(title.starts_with(L"正在恢复")?L"恢复  ":L"检出  ")+std::to_wstring(percent)+L"%";
    label(dc,{u(36),u(4),right,mid},description,fonts.smallFont,RGB(195,205,217));
    auto name=fitPath(dc,target,fonts.compactBold,right-u(36)).text;
    std::replace(name.begin(),name.end(),L'\\',L'/');
    label(dc,{u(36),mid-u(2),right,r.bottom-u(5)},name,fonts.compactBold,white);
    if(percent>0)fill(dc,{1,r.bottom-u(2),1+(r.right-2)*percent/100,r.bottom},tint);

    Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.TranslateTransform(float(u(18)),float(mid));
    g.ScaleTransform(float(u(16))/16,float(u(16))/16);
    if(animate)g.RotateTransform(float((GetTickCount64()/4)%360));
    Gdiplus::Pen pen(rgb(tint),1.5f);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    pen.SetStartCap(Gdiplus::LineCapRound);pen.SetEndCap(Gdiplus::LineCapRound);
    for(int i=0;i<2;++i) {
        g.DrawArc(&pen,-6,-6,12,12,190,137);
        Gdiplus::PointF arrow[]={{1.5f,-3.0f},{5.2f,-3.0f},{5.2f,-6.7f}};
        g.DrawLines(&pen,arrow,3);
        g.RotateTransform(180.f);
    }
}
