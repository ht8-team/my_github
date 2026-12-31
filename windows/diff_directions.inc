// The line keeps its original, tab-expanded source. Only drawing, measuring
// and pointer hit testing ever use the visible representation.
struct ProjectedRow {
    int line,first;
    mygh::patch_text::DirectionText text;
    std::vector<mygh::patch_text::DirectionText::Cell> icons;
};
std::vector<ProjectedRow> projections;
static std::vector<mygh::patch_text::DirectionText::Cell> emojiCells(std::wstring_view value) {
    std::vector<mygh::patch_text::DirectionText::Cell> result;
    // Keep ordinary symbols in the code face unless explicitly requested
    // in emoji presentation. Do not reserve cells for arbitrary surrogates.
    if(value.find_first_of(L"\xd83c\xd83d\xd83e\ufe0f")==value.npos)return result;
    CodeStops map;
    map.build(value);
    for(int i=0,end;i<int(value.size());i=end) {
        end=map.boundary(i+1,1);
        if(end-i<2 || end-i>32 || value[end-1]==0xfe0e)continue;
        bool picture=(value[i]==0xd83c && value[i+1]>=0xdf00) || value[i]==0xd83d ||
                     (value[i]==0xd83e && value[i+1]<=0xdeff);
        bool presentation=value[i]>=0x2300 && value[i]<=0x2bff && value[i+1]==0xfe0f;
        if(picture || presentation)result.push_back({i,end});
    }
    return result;
}
void indexProjections() {
    bidi=0;currentDirection=-1;projections.clear();
    for(int i=0;i<int(lines.size());++i) {
        auto& line=lines[i];
        line.projection=-1;
        auto icons=emojiCells(line.value);
        if(icons.empty() && !mygh::patch_text::hasBidiControl(line.value))continue;
        line.projection=int(projections.size());
        projections.push_back({i,bidi,mygh::patch_text::DirectionText(line.value,icons),std::move(icons)});
        bidi+=int(projections.back().text.markers.size());
    }
}
const std::wstring& visibleText(const Line& line) const {
    return line.projection<0?line.value:projections[line.projection].text.visible;
}
int visibleColumn(const Line& line,int offset) const {
    return line.projection<0?offset:projections[line.projection].text.columns[offset];
}
int rangeEnd(const Line& line,int end) const {
    return line.projection<0?end:projections[line.projection].text.rangeEnd(end);
}
const ProjectedRow& directionAt(int ordinal) const {
    return *std::prev(std::upper_bound(projections.begin(),projections.end(),ordinal,
        [](int n,const ProjectedRow& row){return n<row.first;}));
}
void drawEmoji(HWND h,HDC dc,const Line& line,int x,RECT area,const std::vector<int>& advances) const {
    const auto& row=projections[line.projection];
    RECT clip{};
    if(row.icons.empty() || GetClipBox(dc,&clip)==NULLREGION)return;
    auto first=std::partition_point(row.icons.begin(),row.icons.end(),
        [&](const auto& icon){return advances[icon.end-1]<=clip.left-x;});
    for(auto it=first;it!=row.icons.end();++it) {
        int left=x+(it->start?advances[it->start-1]:0);
        if(left>=clip.right)break;
        RECT box{left,area.top,x+advances[it->end-1],area.bottom};
        auto glyph=std::wstring_view(line.value).substr(it->start,it->end-it->start);
        emojiTiles.draw(h,dc,box,glyph,ink);
    }
}
void drawDirections(HWND h,HDC dc,const Line& line,int x,RECT area,const std::vector<int>& advances) const {
    const auto& row=projections[line.projection];
    auto u=[&](int n){return px(h,n);};
    RECT clip{};
    if(row.text.markers.empty() || GetClipBox(dc,&clip)==NULLREGION)return;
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
