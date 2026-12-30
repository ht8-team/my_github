// Local initials provide stable, offline avatar colors without transmitting
// the authors' email addresses to an avatar service.
COLORREF personColor(const Json& person) {
    constexpr COLORREF palette[]={RGB(48,105,175),RGB(112,77,175),RGB(15,121,112),
        RGB(165,66,103),RGB(154,81,24),RGB(66,85,166),RGB(48,114,66),RGB(120,85,151)};
    unsigned shade=0;
    for(unsigned char c:person.value("email",""))shade=shade*31+c;
    return palette[shade%std::size(palette)];
}
void personAvatar(HWND h,HDC dc,int x,int y,int size,const Json& person,COLORREF backing) {
    auto name=personName(person);
    int rim=px(h,1);
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush edge(rgb(backing)),face(rgb(personColor(person)));
        g.FillEllipse(&edge,x-rim,y-rim,size+rim*2,size+rim*2);
        g.FillEllipse(&face,x,y,size,size);
    }
    if(name.empty())glyph(dc,ACCOUNTS,x+px(h,3),y+px(h,3),size-px(h,6),white);
    else {
        if(IS_HIGH_SURROGATE(name.front()) && name.size()>1)name.resize(2);
        else name=std::wstring(1,wchar_t(towupper(name.front())));
        label(dc,{x,y,x+size,y+size},name,size>=px(h,23)?uiFonts(h).bodyFont:uiFonts(h).smallFont,white,DT_CENTER);
    }
}
// Return the first free pixel after the stack. Expand on hover only when
// there is still room for the caption in a narrow or heavily tagged row.
int drawPeople(HWND h,HDC dc,int left,int top,int right,const Json& people,
               const std::wstring& fallback,COLORREF backing,bool hot) {
    auto u=[&](int n){return px(h,n);};
    int size=u(16);
    if(right-left<size)return left;
    if(people.empty()) {
        avatar(h,dc,left,top,size,fallback);
        return left+size+u(5);
    }
    int count=std::min(3,int(people.size()));
    int step=u(hot?18:10);
    if(size+(count-1)*step+u(38)>right-left)step=u(10);
    while(count>1 && size+(count-1)*step+u(31)>right-left)--count;
    for(int i=count-1;i>=0;--i)personAvatar(h,dc,left+i*step,top,size,people.at(i),backing);
    return left+size+(count-1)*step+u(5);
}
void drawPeopleLink(HWND h,HDC dc,RECT r,bool hot,bool hit,bool disabled) {
    auto u=[&](int n){return px(h,n);};
    auto& summary=localView.summary;
    auto bg=hit?highlight:hot?canvas:surface;
    fill(dc,r,bg);
    int left=drawPeople(h,dc,u(4),(r.bottom-u(16))/2,r.right,summary.people,summary.author,bg,hot);
    int right=r.right-u(3);
    auto& title=summary.author;
    int date=std::min(left+labelWidth(dc,title,uiFonts(h).compactFont)+u(10),right-labelWidth(dc,summary.when,uiFonts(h).smallFont));
    bool showDate=date>=left+std::min(u(50),labelWidth(dc,title,uiFonts(h).compactFont)+u(9));
    if(right>left)label(dc,{left,0,showDate?date-u(8):right,r.bottom},title,uiFonts(h).compactFont,disabled?muted:hot?accent:ink);
    if(showDate)label(dc,{date,0,right,r.bottom},summary.when,uiFonts(h).smallFont,muted);
}
