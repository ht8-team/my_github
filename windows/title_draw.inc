void TitleBar::draw(HWND h,HDC dc,RECT r) const {
    if(!enabled && (!localMode || cloning.job))return;
    int height=px(h,28);
    auto tone=active?RGB(188,197,208):RGB(130,139,150);
    fill(dc,{0,0,r.right,height-1},toolbar);
    fill(dc,{0,height-1,r.right,height},RGB(0,0,0));
    glyph(dc,BRAND,px(h,9),px(h,6),px(h,16),tone);
    if(!localMode || cloning.job)
        label(dc,{px(h,35),0,r.right-controlsWidth(h),height},wide("MyGitHub v" MYGH_VERSION),compactFont,tone);
    else
        label(dc,{px(h,345),0,r.right-controlsWidth(h)-px(h,188),height},wide("v" MYGH_VERSION),smallFont,tone);
}
void TitleBar::button(HWND h,const DRAWITEMSTRUCT& item,bool hot,bool pressed) const {
    auto dc=item.hDC;
    auto r=item.rcItem;
    bool close=item.CtlID==FRAME_CLOSE;
    bool overlay=welcome() && !cloning.job;
    auto fg=hot?white:active?RGB(174,181,190):RGB(126,134,145);
    if(hot) {
        fill(dc,r,close?(pressed?RGB(191,15,29):RGB(232,17,35)):
            (pressed?RGB(102,102,102):RGB(136,136,136)));
    } else if(overlay) {
        // Align the transparent welcome controls with the original vector sky.
        RECT client{};GetClientRect(h,&client);
        POINT p{};MapWindowPoints(item.hwndItem,h,&p,1);
        int save=SaveDC(dc);
        OffsetViewportOrgEx(dc,-p.x,-p.y,nullptr);
        welcomeSky(dc,{welcomeLayout(h,client).split,0,client.right,client.bottom});
        RestoreDC(dc,save);
        fg=active?RGB(216,227,240):RGB(155,171,189);
    } else fill(dc,r,toolbar);
    if(!overlay)fill(dc,{0,r.bottom-1,r.right,r.bottom},RGB(0,0,0));
    int size=px(h,10),stroke=px(h,1),offset=px(h,2);
    int x=(r.right-size)/2,y=(r.bottom-size)/2;
    auto line=[&](int a,int b,int width,int height){fill(dc,{a,b,a+width,b+height},fg);};
    if(close) {
        Gdiplus::Graphics graphics(dc);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Pen pen(rgb(fg),float(size)/10.f);
        graphics.DrawLine(&pen,x,y,x+size-1,y+size-1);
        graphics.DrawLine(&pen,x,y+size-1,x+size-1,y);
    } else if(item.CtlID==FRAME_MINIMIZE)line(x,y+size/2,size,stroke);
    else {
        if(IsZoomed(h)) {
            line(x+offset,y,size-offset,stroke);
            line(x+offset,y,stroke,offset);
            line(x+size-stroke,y,stroke,size-offset);
            line(x+size-offset,y+size-offset-stroke,offset,stroke);
            y+=offset;size-=offset;
        }
        line(x,y,size,stroke);line(x,y+size-stroke,size,stroke);
        line(x,y,stroke,size);line(x+size-stroke,y,stroke,size);
    }
}
