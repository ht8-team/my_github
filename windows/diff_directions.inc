// The line keeps its original, tab-expanded source. Only drawing, measuring
// and pointer hit testing ever use the visible representation.
struct DirectionRow {
    int line,first;
    mygh::patch_text::DirectionText text;
};
std::vector<DirectionRow> directions;
void indexDirections() {
    bidi=0;currentDirection=-1;directions.clear();
    for(int i=0;i<int(lines.size());++i) {
        auto& line=lines[i];
        line.direction=-1;
        if(!mygh::patch_text::hasBidiControl(line.value))continue;
        line.direction=int(directions.size());
        directions.push_back({i,bidi,mygh::patch_text::DirectionText(line.value)});
        bidi+=int(directions.back().text.markers.size());
    }
}
const std::wstring& visibleText(const Line& line) const {
    return line.direction<0?line.value:directions[line.direction].text.visible;
}
int visibleColumn(const Line& line,int offset) const {
    return line.direction<0?offset:directions[line.direction].text.columns[offset];
}
const DirectionRow& directionAt(int ordinal) const {
    return *std::prev(std::upper_bound(directions.begin(),directions.end(),ordinal,
        [](int n,const DirectionRow& row){return n<row.first;}));
}
void drawDirections(HWND h,HDC dc,const Line& line,int x,RECT area,const std::vector<int>& advances) const {
    const auto& row=directions[line.direction];
    auto u=[&](int n){return px(h,n);};
    RECT clip{};
    if(GetClipBox(dc,&clip)==NULLREGION)return;
    int ordinal=row.first;
    for(int pos:row.text.markers) {
        bool active=currentDirection==ordinal++;
        int left=x+(pos?advances[pos-1]:0),end=x+advances[pos];
        if(end<=clip.left)continue;
        if(left>=clip.right)break;
        auto bg=active?(dark?RGB(255,201,96):RGB(140,69,0)):(dark?RGB(106,70,19):RGB(255,224,143));
        auto fg=active?(dark?RGB(30,25,10):white):(dark?RGB(255,233,180):RGB(95,47,0));
        auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
        auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc,bg);
        RoundRect(dc,left,area.top+u(1),end,area.bottom-u(1),u(5),u(5));
        SelectObject(dc,brush);SelectObject(dc,pen);
        label(dc,{left,area.top,end,area.bottom},std::wstring(mygh::patch_text::directionName(line.value[pos])),
            uiFonts(h).compactBold,fg,DT_CENTER);
    }
}
