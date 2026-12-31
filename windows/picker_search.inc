// Shared by the native picker dialog. The inline history filter and the
// merge dialog use different controls and never enter this layout.
bool composing=false;
int matchHeight(HWND h,const Item& item) const {
    return item.match==Item::Match::Title?0:std::max(px(h,18),uiFonts(h).metrics.compact+px(h,2));
}
// When the best match is hidden behind an alias, show the exact source
// underneath. Keep the first hit in view even in a deep Windows path.
void drawMatch(HWND h,HDC dc,RECT box,int index,bool active) const {
    const auto& item=items[index];
    bool remote=item.match==Item::Match::Remote;
    const auto& value=remote?item.remote:entries[index];
    ChangeList::Spans hits;
    if(!search.rank(remote?item.remoteKey:item.folded,&hits) || hits.empty())return;
    drawHits(dc,box,value,uiFonts(h).smallFont,active?white:muted,active,hits);
}
static void drawHits(HDC dc,RECT box,const std::wstring& value,HFONT font,COLORREF color,bool active,
                     const ChangeList::Spans& hits) {
    if(hits.empty()){label(dc,box,value,font,color);return;}
    int room=box.right-box.left;
    int dots=labelWidth(dc,L"…",font);
    if(room<dots*3)return;
    std::vector<int> ends(value.size());
    auto old=SelectObject(dc,font);
    SIZE size{};
    bool ok=GetTextExtentExPointW(dc,value.data(),int(value.size()),INT_MAX,nullptr,ends.data(),&size);
    SelectObject(dc,old);
    if(!ok){label(dc,box,value,font,color);return;}
    auto x=[&](int i){return i?ends.at(i-1):0;};
    int first=0,last=int(value.size());
    if(size.cx>room) {
        auto [start,stop]=hits.front();
        int offset=std::min(int(size.cx)-room+dots,std::max(0,x(start)-(room-2*dots-(x(stop)-x(start)))/2));
        offset=std::min(offset,x(start));
        first=int(std::upper_bound(ends.begin(),ends.end(),offset)-ends.begin());
        if(first && first<last && IS_LOW_SURROGATE(value[first]))--first;
        if(first) {
            label(dc,{box.left,box.top,box.left+dots,box.bottom},L"…",font,color);
            box.left+=dots;room-=dots;
        }
        if(size.cx-x(first)>room) {
            last=int(std::upper_bound(ends.begin(),ends.end(),x(first)+room-dots)-ends.begin());
            if(last && IS_HIGH_SURROGATE(value[last-1]))--last;
            label(dc,{box.left+x(last)-x(first),box.top,box.right,box.bottom},L"…",font,color);
        }
    }
    // Draw the same run for both the base and the emphasis to preserve
    // shaping across the hit boundaries.
    auto visible=value.substr(first,last-first);
    label(dc,box,visible,font,color);
    for(auto [a,b]:hits) {
        a=std::max(a,first);b=std::min(b,last);
        if(a>=b)continue;
        RECT mark{box.left+x(a)-x(first),box.top,box.left+x(b)-x(first),box.bottom};
        int saved=SaveDC(dc);
        if(!saved)break;
        IntersectClipRect(dc,mark.left,mark.top,mark.right,mark.bottom);
        fill(dc,mark,active?RGB(8,70,145):dark?RGB(109,83,25):RGB(255,231,153));
        label(dc,box,visible,font,active?white:ink);
        RestoreDC(dc,saved);
    }
}
int actionWidth() const {return repository()?66:trees()?102:pullTab?32:88;}
RECT searchFrame(HWND h) const {
    RECT r{};GetClientRect(h,&r);
    int top=tabHeight(h);
    return {px(h,10),top+px(h,10),r.right-px(h,actionWidth()+18),top+px(h,39)};
}
void layoutSearch(HWND h,bool force=false) const {
    auto clear=GetDlgItem(h,PICKER_CLEAR);
    if(!clear)return;
    auto field=GetDlgItem(h,QUERY);
    bool show=GetWindowTextLengthW(field)>0;
    if(!force && show==bool(GetWindowLongPtrW(clear,GWL_STYLE)&WS_VISIBLE))return;
    auto u=[&](int n){return px(h,n);};
    auto r=searchFrame(h);
    int mid=(r.top+r.bottom)/2;
    int x=r.left+u(26),end=r.right-u(show?27:7);
    int height=std::min(u(23),std::max(u(18),uiFonts(h).metrics.compact));
    if(!show && GetFocus()==clear)SetFocus(field);
    MoveWindow(field,x,mid-height/2,std::max(1,end-x),height,TRUE);
    send(h,QUERY,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
    MoveWindow(clear,r.right-u(25),mid-u(11),u(22),u(22),TRUE);
    ShowWindow(clear,show?SW_SHOWNA:SW_HIDE);
    InvalidateRect(h,&r,TRUE);
}
void clearSearch(HWND h) {
    if(!GetDlgItem(h,PICKER_CLEAR))return;
    SetFocus(GetDlgItem(h,QUERY));
    if(GetWindowTextLengthW(GetDlgItem(h,QUERY)))set(h,QUERY,L"");
}
void drawClear(HWND h,const DRAWITEMSTRUCT& d) const {
    auto r=d.rcItem;
    bool hot=hovered==d.hwndItem || (d.itemState&(ODS_SELECTED|ODS_FOCUS));
    fill(d.hDC,r,surface);
    if(hot) {
        Gdiplus::Graphics g(d.hDC);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush bg(rgb(highlight));
        g.FillEllipse(&bg,1,1,int(r.right)-2,int(r.bottom)-2);
    }
    int size=px(h,14);
    glyph(d.hDC,DIFF_CLOSE,(r.right-size)/2,(r.bottom-size)/2,size,hot?accent:muted);
    if((d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT))DrawFocusRect(d.hDC,&r);
}
void emptyRepositories(HWND h,HDC dc,RECT r) const {
    auto u=[&](int n){return px(h,n);};
    auto& f=uiFonts(h);
    int cx=r.right/2,room=r.bottom-u(49),mid=u(49)+room/2;
    bool art=room>=u(212);
    int title=mid-u(art?12:45);
    if(art) {
        using namespace Gdiplus;
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(float(cx),float(title-u(46)));
        float scale=u(100)/100.f;g.ScaleTransform(scale,scale);
        SolidBrush shade(rgb(highlight)),paper(rgb(surface));
        Pen edge(rgb(dark?RGB(106,141,176):RGB(119,151,184)),1.6f),lens(rgb(accent),2.6f);
        edge.SetLineJoin(LineJoinRound);lens.SetEndCap(LineCapRound);
        g.FillEllipse(&shade,-62,23,124,10);
        Point cover[]={{-29,-25},{16,-25},{16,21},{-29,21},{-34,16},{-34,-20}};
        g.FillPolygon(&paper,cover,6);g.DrawPolygon(&edge,cover,6);
        g.DrawLine(&edge,-24,-24,-24,12);g.DrawLine(&edge,-33,13,16,13);
        g.DrawLine(&edge,-16,-13,6,-13);g.DrawLine(&edge,-16,-5,-3,-5);
        g.FillEllipse(&paper,0,-9,33,33);g.DrawEllipse(&lens,0,-9,33,33);
        g.DrawLine(&lens,29,19,40,30);
        for(auto p:{Point(-49,0),Point(36,-20)}) {
            g.DrawLine(&edge,p.X-4,p.Y,p.X+4,p.Y);g.DrawLine(&edge,p.X,p.Y-4,p.X,p.Y+4);
        }
    }
    label(dc,{u(6),title,r.right-u(6),title+u(26)},entries.empty()?L"尚未添加本地仓库":L"找不到匹配的仓库",
          r.right>=u(215)?f.heading:f.compactBold,ink,DT_CENTER);
    int y=title+u(32);
    if(!entries.empty() && room>=u(244)) {
        label(dc,{u(6),y,r.right-u(6),y+u(22)},L"试试仓库名、别名或目录",f.compactFont,muted,DT_CENTER);
        y+=u(28);
    }
    auto hint=[&](const std::wstring& name,const std::wstring& keys) {
        int width=labelWidth(dc,name,f.compactFont)+labelWidth(dc,keys,f.compactFont)+u(21);
        int x=std::max(u(6),cx-width/2);
        if(width>r.right-u(12))label(dc,{0,y,r.right,y+u(24)},keys,f.compactFont,muted,DT_CENTER);
        else drawShortcut(h,dc,{x,y,r.right-u(6),y+u(24)},name+L"    "+keys);
        y+=u(27);
    };
    hint(L"添加本地仓库",L"Ctrl+O");
    hint(L"克隆仓库",L"Ctrl+Shift+O");
}
