// Examples are static controls. A draft must not reflow the working diff,
// change its selection, contact GitHub or open the browser.
void drawAccessibilitySample(HWND h,const DRAWITEMSTRUCT& item,const prefs::Settings& settings,const FontSet& sample) {
    auto dc=item.hDC;
    auto r=item.rcItem;
    auto u=[&](int n){return px(h,n);};
    fill(dc,r,border());
    InflateRect(&r,-1,-1);
    fill(dc,r,canvas);
    if(item.CtlID==OPT_LINK_SAMPLE) {
        int x=r.left+u(12);
        auto part=[&](const wchar_t* value,bool link=false) {
            auto end=x+labelWidth(dc,value,sample.compactFont);
            label(dc,{x,r.top,end+1,r.bottom},value,sample.compactFont,link?accent:ink);
            if(link && settings.underlineLinks) {
                int y=(r.top+r.bottom)/2+u(9);
                fill(dc,{x,y,end,y+1},accent);
            }
            x=end;
        };
        part(L"修复 ");part(L"#128",true);part(L" 中的显示问题");
        return;
    }
    bool marks=settings.showDiffCheckMarks;
    int group=r.left+u(marks?22:14),edge=group+u(marks?68:48);
    int rowHeight=std::min(u(22),int(r.bottom-r.top)/3);
    int top=(r.top+r.bottom-rowHeight*3)/2;
    fill(dc,r,surface);
    for(int i=0;i<3;++i) {
        int y=top+i*rowHeight,end=y+rowHeight;
        bool changed=i>0;
        if(changed)fill(dc,{group,y,r.right,end},dark?RGB(19,55,35):RGB(218,251,225));
        fill(dc,{r.left,y,group,end},changed?highlight:canvas);
        if(i==1)fill(dc,{group,y,edge,end},blue);
        if(i==2)fill(dc,{group,y,edge,end},dark?RGB(26,71,47):RGB(186,242,201));
        fill(dc,{edge,y,edge+1,end},border());
        if(i==1 && marks)glyph(dc,PICKER_LIST,group+u(4),(y+end-u(15))/2,u(15),white);
        if(i==2 && marks)fill(dc,{group+u(9),(y+end)/2-u(2),group+u(14),(y+end)/2+u(3)},muted);
        label(dc,{group,y,edge-u(6),end},std::to_wstring(40+i),sample.mono,i==1?white:muted,DT_RIGHT);
        label(dc,{edge+u(7),y,r.right-u(5),end},
              !i?L"  loadRecent();":i==1?L"+ loadPinned();":L"+ updateView();",sample.mono,ink);
    }
    int x=(r.left+group)/2,mid=top+rowHeight+rowHeight/2;
    auto bar=dark && !marks?accent:blue;
    fill(dc,{x-u(1),top+rowHeight+u(3),x+u(1),top+rowHeight*3-u(3)},bar);
    if(marks)fill(dc,{x-u(7),mid-u(7),x+u(7),mid+u(7)},blue);
    fill(dc,{x-u(4),mid-u(1),x+u(4),mid+u(1)},marks?white:bar);
}
