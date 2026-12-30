// A handle belongs to both sides, even on a split row with an empty cell.
// Use the signed keys of the unmodified patch for every action.
int hotGroup=-1;
int groupAt(int row) const {
    int i=logical(row,false,true);
    return i<0?-1:lines[i].group;
}
int groupHit(HWND h,int row,int x) const {
    int start=split()?width(h)/2:0;
    return x>=start && x<start+groupWidth(h,true)?groupAt(row):-1;
}
std::vector<int> groupKeys(int id) const {
    std::vector<int> keys;
    if(size_t(id)<groups.size()) {
        const auto& group=groups[id];
        keys.reserve(group.size());
        for(int i=group.first;i<=group.last;++i)keys.push_back(lines[i].key);
    }
    return keys;
}
bool toggleGroup(int id) {
    if(size_t(id)>=groups.size())return false;
    auto& group=groups[id];
    anchor=-1;
    return changeRange(group.first,group.last,!group.full());
}
void drawGroup(HWND h,HDC dc,const DRAWITEMSTRUCT& item,int left) const {
    int row=int(item.itemID),id=groupAt(row);
    if(id<0)return;
    auto group=groups[id];
    group.selected=lineDrag.projected(group.selected,group.first,group.last);
    auto u=[&](int n){return px(h,n);};
    int top=item.rcItem.top,bottom=item.rcItem.bottom;
    int right=left+groupWidth(h,true);
    bool first=id!=groupAt(row-1),last=id!=groupAt(row+1);
    bool hot=hotGroup==id;
    auto shade=hot?highlight:group.selected?(dark?RGB(28,52,83):RGB(221,236,255)):canvas;
    fill(dc,{left,top,right,bottom},shade);
    fill(dc,{left,top,left+1,bottom},border());
    fill(dc,{right-1,top,right,bottom},border());
    int cx=(left+right)/2,cy=(top+bottom)/2;
    if(!preferences.showDiffCheckMarks) {
        auto color=hot || (dark && group.selected)?accent:group.selected?blue:muted;
        int half=group.full()?u(3):std::max(1,u(1));
        fill(dc,{cx-half,top+(first?u(3):0),cx+half,bottom-(last?u(3):0)},color);
        if(group.selected && !group.full() && first)fill(dc,{cx-u(4),cy-u(1),cx+u(4),cy+u(1)},color);
        return;
    }
    if(!last || !first)fill(dc,{cx-u(1),first?cy:top,cx+u(1),last?cy:bottom},
                            hot?accent:group.selected?blue:border());
    if(!first)return;
    int radius=u(7);
    auto pen=CreatePen(PS_SOLID,1,group.selected?blue:hot?accent:muted);
    auto oldPen=SelectObject(dc,pen);
    auto oldBrush=SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,group.selected?blue:surface);
    RoundRect(dc,cx-radius,cy-radius,cx+radius+1,cy+radius+1,u(6),u(6));
    SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
    if(group.selected) {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Pen mark(rgb(white),float(u(2)));
        if(group.full()) {
            g.DrawLine(&mark,cx-u(4),cy,cx-u(1),cy+u(3));
            g.DrawLine(&mark,cx-u(1),cy+u(3),cx+u(4),cy-u(3));
        } else g.DrawLine(&mark,cx-u(4),cy,cx+u(4),cy);
    }
}
