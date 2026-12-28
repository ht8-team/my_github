// The history list retains capture and keyboard focus. The panel is a
// paint-only child, so opening it cannot switch branches or end the drag.
bool HistoryDrag::canPick() const {
    return localMode && localLog && !localView.detached && !localView.choosing &&
        localView.amendSha.empty() && !rows.empty() &&
        (localView.incoming?localView.comparing():desktop.branches.size()>1);
}
std::wstring HistoryDrag::hint() const {
    std::wstring result=allowed()?L"拖到行间重排，拖到提交上压缩    ·    ":L"";
    if(canPick())result+=L"拖到「当前分支」拣选    ·    ";
    return result+L"Esc 取消";
}
void HistoryDrag::drawPanel(HWND h,const DRAWITEMSTRUCT& d) const {
    auto dc=d.hDC;
    auto u=[&](int n){return px(h,n);};
    auto r=d.rcItem;
    fill(dc,r,border());
    InflateRect(&r,-1,-1);fill(dc,r,surface);
    int width=r.right,head=u(46),height=u(34);
    label(dc,{u(15),0,width-u(95),head},L"拣选 "+std::to_wstring(source.size())+L" 个提交到…",bodyFont,ink);
    label(dc,{width-u(96),0,width-u(15),head},L"本地分支",smallFont,muted,DT_RIGHT);
    fill(dc,{1,head-1,width,head},border());
    for(int i=0;i<visible;++i) {
        const auto& entry=destinations.at(top+i);
        int y=head+i*height;
        bool selected=over==top+i;
        auto name=entry.value("name","");
        auto tip=wide(entry.value("tip","").substr(0,8));
        if(name==desktop.version.value("branch",""))tip=L"当前分支";
        else if(name==desktop.displayDefault)tip=L"默认分支";
        if(selected)fill(dc,{1,y,width,y+height},blue);
        auto detail=selected?white:muted;
        glyph(dc,BRANCH_PICK,u(14),y+(height-u(16))/2,u(16),detail);
        label(dc,{u(40),y,width-u(96),y+height},wide(name),compactBold,selected?white:ink);
        label(dc,{width-u(92),y,width-u(16),y+height},tip,smallFont,detail,DT_RIGHT);
    }
    int end=head+visible*height;
    if(int(destinations.size())>visible) {
        int n=int(destinations.size()),track=end-head;
        int thumb=std::max(u(18),MulDiv(track,visible,n));
        int pos=head+MulDiv(track-thumb,top,n-visible);
        fill(dc,{width-u(4),pos,width,pos+thumb},muted);
    }
    fill(dc,{1,end,width,r.bottom},canvas);
    fill(dc,{1,end,width,end+1},border());
    bool here=over>=0 && destinations.at(over).at("name")==desktop.version.at("branch");
    label(dc,{u(14),end,width-u(12),r.bottom},here?L"松开预览    ·    确认后更新当前工作区":
        L"松开预览    ·    按住 Shift 松开可在拣选后切换",smallFont,muted);
}
bool HistoryDrag::hoverBranch(HWND h,POINT pt) {
    auto list=GetDlgItem(h,ITEMS);
    MapWindowPoints(list,h,&pt,1);
    RECT button{};GetWindowRect(GetDlgItem(h,BRANCH_PICK),&button);
    MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&button),2);
    bool onButton=PtInRect(&button,pt);
    if(!panel && onButton) {
        destinations=desktop.pickTargets();
        if(destinations.empty())return false;
        RECT client{};GetClientRect(h,&client);
        auto u=[&](int n){return px(h,n);};
        int room=client.bottom-button.bottom-u(32)-u(46)-u(36);
        visible=std::min({10,int(destinations.size()),room/u(34)});
        if(visible<=0)return false;
        int width=std::min(int(client.right),std::max(u(344),int(button.right-button.left)));
        int left=std::min(int(button.left),int(client.right)-width);
        panel=CreateWindowExW(0,L"STATIC",L"拣选目标分支",WS_CHILD|SS_OWNERDRAW, left,button.bottom,
            width,u(46)+visible*u(34)+u(36),h,(HMENU)DROP_BRANCHES,app,nullptr);
        if(!panel){closePanel();return false;}
        InvalidateRect(GetDlgItem(h,BRANCH_PICK),nullptr,FALSE);
        SetWindowPos(panel,HWND_TOP,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE|SWP_SHOWWINDOW);
    }
    if(!panel)return false;
    MapWindowPoints(h,panel,&pt,1);
    RECT area{};GetClientRect(panel,&area);
    if(!onButton && !PtInRect(&area,pt)){closePanel();return false;}
    int next=-1;
    int y=pt.y-px(h,46),height=px(h,34);
    if(!onButton && pt.x>0 && pt.x<area.right-1 && y>=0 && y<visible*height)next=top+y/height;
    if(next!=over){over=next;InvalidateRect(panel,nullptr,FALSE);}
    SetCursor(LoadCursorW(nullptr,over>=0?IDC_HAND:IDC_ARROW));
    if(over>=0)set(h,STATUS,L"松开预览拣选到 "+wide(destinations.at(over).value("name",""))+L"    ·    Esc 取消");
    else set(h,STATUS,L"拖到目标分支上松开    ·    滚轮浏览分支    ·    Esc 取消");
    return true;
}
void HistoryDrag::scrollPanel(HWND h,int delta) {
    int next=std::clamp(top+delta,0,int(destinations.size())-visible);
    if(next==top)return;
    top=next;
    InvalidateRect(panel,nullptr,FALSE);
    move(h,pointer);
}
