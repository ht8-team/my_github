// The history list retains capture and keyboard focus. The panel only paints;
// opening a tab does not check out a branch or modify the repository.
#include "drop_pulls.inc"
bool HistoryDrag::canPick() const {
    return localMode && localLog && !localView.detached && !localView.choosing &&
        localView.amendSha.empty() && !rows.empty() &&
        ((localView.incoming?localView.comparing():desktop.branches.size()>1 || rows.front().value("parents",0)>0) ||
         (desktop.origin.contains("repo") && (selected<0 || !accounts.at(selected).contains("sshRepo"))));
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
    int width=r.right,head=u(46),height=rowHeight(h),end=r.bottom+1-u(36);
    fill(dc,{1,head-1,width,head},border());
    if(pulls.repo.empty()) {
        label(dc,{u(15),0,width-u(95),head},L"拣选 "+displayCount(source.size())+L" 个提交到…",uiFonts(h).bodyFont,ink);
        label(dc,{width-u(96),0,width-u(15),head},L"本地分支",uiFonts(h).smallFont,muted,DT_RIGHT);
    } else {
        int middle=(width+1)/2;
        auto title=std::wstring(pulls.parent.is_object()?L"上游拉取请求":L"拉取请求");
        auto count=pulls.page?displayCount(pulls.items.size())+(pulls.more?L"+":L""):L"";
        label(dc,{1,1,middle,head},L"本地分支",uiFonts(h).compactBold,pulls.active?muted:accent,DT_CENTER);
        countTab(h,dc,{middle,1,width,head},title,count,uiFonts(h).compactBold,pulls.active?accent:muted);
        fill(dc,{pulls.active?middle:1,head-u(2),pulls.active?width:middle,head},blue);
    }
    if(offerNew && !pulls.active) {
        int bottom=rowsTop(h),mid=(head+bottom)/2;
        auto color=overNew?white:accent;
        fill(dc,{1,head,width,bottom},overNew?blue:surface);
        fill(dc,{u(15),mid-u(1),u(29),mid+u(1)},color);
        fill(dc,{u(21),mid-u(7),u(23),mid+u(7)},color);
        label(dc,{u(40),head,width-u(120),bottom},L"新建分支…",uiFonts(h).compactBold,color);
        label(dc,{width-u(120),head,width-u(16),bottom},L"选择起点",uiFonts(h).smallFont,overNew?white:muted,DT_RIGHT);
        fill(dc,{1,bottom-1,width,bottom},border());
        head=bottom;
    } else if(!visible) {
        auto message=!pulls.active?L"没有其他本地分支":pulls.task.valid()?L"正在加载拉取请求…":
            !pulls.error.empty()?pulls.error.c_str():L"暂无开放的拉取请求";
        int mid=(head+end)/2;
        label(dc,{u(12),mid-u(24),width-u(12),mid},wide(pulls.repo),uiFonts(h).compactBold,ink,DT_CENTER);
        label(dc,{u(12),mid,width-u(12),mid+u(24)},message,uiFonts(h).smallFont,muted,DT_CENTER);
    }
    for(int i=0;i<visible;++i) {
        const auto& entry=targets().at(top+i);
        int y=head+i*height;
        bool selected=over==top+i;
        if(selected)fill(dc,{1,y,width,y+height},blue);
        auto detail=selected?white:muted;
        if(pulls.active) {
            bool same=entry.at("sha")==desktop.version.at("head");
            auto color=selected?white:same || entry.value("draft",false)?muted:dark?RGB(63,185,80):RGB(26,127,55);
            glyph(dc,PICKER_PULLS,u(13),y+u(5),u(16),color);
            auto tag=L"#"+wide(entry.value("number",""));
            auto by=wide(entry.value("author",""))+L"  ·  "+wide(entry.value("head",""));
            if(same)by=L"当前提交  ·  "+by;
            else if(entry.value("draft",false))by=L"草稿  ·  "+by;
            label(dc,{u(39),y+u(3),width-u(79),y+height/2},wide(entry.value("title","")),uiFonts(h).compactBold,same?muted:selected?white:ink);
            label(dc,{width-u(78),y+u(3),width-u(13),y+height/2},tag,uiFonts(h).smallFont,detail,DT_RIGHT);
            label(dc,{u(39),y+height/2,width-u(13),y+height-u(3)},by,uiFonts(h).smallFont,detail);
        } else {
            auto name=entry.value("name","");
            auto tip=wide(entry.value("tip","").substr(0,8));
            if(name==desktop.version.value("branch",""))tip=L"当前分支";
            else if(name==desktop.displayDefault)tip=L"默认分支";
            glyph(dc,BRANCH_PICK,u(14),y+(height-u(16))/2,u(16),detail);
            label(dc,{u(40),y,width-u(96),y+height},wide(name),uiFonts(h).compactBold,selected?white:ink);
            label(dc,{width-u(92),y,width-u(16),y+height},tip,uiFonts(h).smallFont,detail,DT_RIGHT);
        }
    }
    if(visible && int(targets().size())>visible) {
        int n=int(targets().size()),track=end-head;
        int thumb=std::max(u(18),MulDiv(track,visible,n));
        int pos=head+MulDiv(track-thumb,top,n-visible);
        fill(dc,{width-u(4),pos,width,pos+thumb},muted);
    }
    fill(dc,{1,end,width,r.bottom},canvas);
    fill(dc,{1,end,width,end+1},border());
    bool here=!pulls.active && over>=0 && targets().at(over).at("name")==desktop.version.at("branch");
    std::wstring note=here?L"松开预览    ·    确认后更新当前工作区":L"松开预览    ·    按住 Shift 松开可在拣选后切换";
    if(pulls.active) {
        note=displayCount(source.size())+L" 个提交   ·   松开核对 PR 和本地分支";
        if(!pulls.error.empty())note=L"加载失败   ·   向下滚动重试";
        else if(!visible)note=destinations.empty()?L"按 Esc 取消拖动":L"悬停「本地分支」切换目标   ·   Esc 取消";
        else if(pulls.task.valid())note=L"正在加载更多拉取请求…";
        else if(pulls.more && top+visible==int(pulls.items.size()))note=L"向下滚动加载更多拉取请求";
    }
    if(overNew || (!pulls.active && offerNew && !visible))note=L"松开填写分支名    ·    确认拣选后创建";
    label(dc,{u(14),end,width-u(12),r.bottom},note,uiFonts(h).smallFont,muted);
}
bool HistoryDrag::hoverBranch(HWND h,POINT pt) {
    auto list=GetDlgItem(h,ITEMS);
    MapWindowPoints(list,h,&pt,1);
    RECT button{};GetWindowRect(GetDlgItem(h,BRANCH_PICK),&button);
    MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&button),2);
    bool onButton=PtInRect(&button,pt);
    if(!panel && onButton) {
        destinations=desktop.pickTargets();
        offerNew=!destinations.empty() || (!localView.incoming && !source.empty() &&
            size_t(*source.rbegin())<rows.size() && rows.at(*source.rbegin()).value("parents",0)>0);
        if(selected<0 || !accounts.at(selected).contains("sshRepo")) {
            pulls.repo=desktop.contributionRepo();pulls.path=desktop.path;
            pulls.version=desktop.version;pulls.parent=desktop.forkParent();
            if(selected>=0)pulls.account=accounts.at(selected).value("id","");
        }
        if(!offerNew && pulls.repo.empty()){closePanel();return false;}
        RECT client{};GetClientRect(h,&client);
        auto u=[&](int n){return px(h,n);};
        int width=std::min(int(client.right),std::max(u(344),int(button.right-button.left)));
        int left=std::min(int(button.left),int(client.right)-width);
        panel=CreateWindowExW(0,L"STATIC",L"拣选目标",WS_CHILD|SS_OWNERDRAW,left,button.bottom,
            width,u(46),h,(HMENU)DROP_BRANCHES,app,nullptr);
        if(!panel){closePanel();return false;}
        if(!offerNew){pulls.active=true;pulls.load();}
        InvalidateRect(GetDlgItem(h,BRANCH_PICK),nullptr,FALSE);
        resizePanel(h);
    }
    if(!panel)return false;
    if(!pulls.repo.empty() && !pulls.current()){closePanel();return false;}
    MapWindowPoints(h,panel,&pt,1);
    RECT area{};GetClientRect(panel,&area);
    if(!onButton && !PtInRect(&area,pt)){closePanel();return false;}
    int next=-1,y=pt.y-px(h,46);
    if(!onButton && y<0 && !pulls.repo.empty()) {
        bool tab=pt.x>=area.right/2;
        if(tab!=pulls.active) {
            pulls.active=tab;top=wheel=0;over=-1;
            if(tab && !pulls.page)pulls.load();
            resizePanel(h);
        }
    }
    int height=rowHeight(h);
    bool inside=!onButton && pt.x>0 && pt.x<area.right-1;
    bool create=inside && y>=0 && pt.y<rowsTop(h);
    y=pt.y-rowsTop(h);
    if(inside && y>=0 && y<visible*height)next=top+y/height;
    bool same=next>=0 && pulls.active && pulls.items.at(next).at("sha")==desktop.version.at("head");
    if(same)next=-1;
    if(next!=over || create!=overNew){over=next;overNew=create;InvalidateRect(panel,nullptr,FALSE);}
    SetCursor(LoadCursorW(nullptr,same?IDC_NO:over>=0 || overNew?IDC_HAND:IDC_ARROW));
    if(overNew)set(h,STATUS,L"松开新建分支并拣选 "+displayCount(source.size())+L" 个提交    ·    Shift 默认切换到新分支    ·    Esc 取消");
    else if(same)set(h,STATUS,L"此拉取请求已在当前提交，不能作为拣选目标");
    else if(over>=0 && pulls.active)set(h,STATUS,L"松开核对 "+wide(pulls.repo)+L" #"+wide(pulls.items.at(over).value("number",""))+L"    ·    不会推送");
    else if(over>=0)set(h,STATUS,L"松开预览拣选到 "+wide(destinations.at(over).value("name",""))+L"    ·    Esc 取消");
    else set(h,STATUS,pulls.active?L"拖到拉取请求上松开    ·    Shift 拣选后切换    ·    Esc 取消":
        pulls.repo.empty()?L"拖到目标分支上松开    ·    滚轮浏览分支    ·    Esc 取消":L"悬停切换分支或拉取请求    ·    Esc 取消");
    return true;
}
void HistoryDrag::scrollPanel(HWND h,int delta) {
    int last=int(targets().size())-visible;
    int next=std::clamp(top+delta,0,last);
    if(next==top) {
        if(delta>0 && pulls.active && (pulls.more || !pulls.error.empty())) {
            pulls.load();InvalidateRect(panel,nullptr,FALSE);
        }
        return;
    }
    top=next;
    InvalidateRect(panel,nullptr,FALSE);
    move(h,pointer);
}
