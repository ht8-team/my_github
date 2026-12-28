// Small, resolution-independent illustration for the clean worktree.
void drawPaperStack(HWND h,HDC dc,int x,int y) {
    using namespace Gdiplus;
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(float(x),float(y));
    auto scale=px(h,73)/73.f;g.ScaleTransform(scale,scale);
    SolidBrush shadow(rgb(dark?RGB(38,55,74):RGB(217,231,248)));
    SolidBrush page(rgb(surface)),tint(rgb(dark?RGB(33,52,76):RGB(232,243,255)));
    Pen line(rgb(dark?RGB(118,152,190):RGB(103,143,186)),1.4f);
    line.SetLineJoin(LineJoinRound);
    g.FillEllipse(&shadow,2,58,68,9);
    auto sheet=[&](int x,int y,SolidBrush& brush){
        Point points[]={{x,y+11},{x+26,y},{x+54,y+13},{x+28,y+25}};
        g.FillPolygon(&brush,points,4);g.DrawPolygon(&line,points,4);
    };
    sheet(8,31,tint);sheet(10,24,page);sheet(6,16,tint);sheet(9,8,page);
    Pen rule(rgb(accent),1.8f);
    rule.SetStartCap(LineCapRound);rule.SetEndCap(LineCapRound);
    g.DrawLine(&rule,24,18,38,24);g.DrawLine(&rule,31,15,45,21);g.DrawLine(&rule,38,13,47,17);
    SolidBrush green(rgb(dark?RGB(46,160,67):RGB(26,127,55)));
    g.FillEllipse(&page,43,36,28,28);g.FillEllipse(&green,45,38,24,24);
    Pen tick(rgb(white),2.3f);tick.SetLineJoin(LineJoinRound);
    Point check[]={{51,50},{55,54},{63,45}};
    g.DrawLines(&tick,check,3);
}
void drawShortcut(HWND h,HDC dc,RECT r,const std::wstring& hint) {
    auto u=[&](int n){return px(h,n);};
    auto pos=hint.rfind(L"    ");
    if(pos==hint.npos){label(dc,r,hint,compactFont,muted);return;}
    auto keys=hint.substr(pos+4);
    int width=labelWidth(dc,keys,compactFont)+u(12);
    int left=std::min<int>(r.left+labelWidth(dc,hint.substr(0,pos),compactFont)+u(9),r.right-width);
    label(dc,{r.left,r.top,left-u(6),r.bottom},hint.substr(0,pos),compactFont,muted);
    int mid=(r.top+r.bottom)/2;
    auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCPenColor(dc,border());SetDCBrushColor(dc,canvas);
    RoundRect(dc,left,mid-u(9),left+width,mid+u(10),u(6),u(6));
    SelectObject(dc,pen);SelectObject(dc,brush);
    label(dc,{left,r.top,left+width,r.bottom},keys,compactFont,ink,DT_CENTER);
}
void drawCleanView(HWND h,HDC dc,const SuggestionLayout& panel) {
    auto u=[&](int n){return px(h,n);};
    int x=panel.left,y=panel.top,end=panel.right;
    bool editing=!localView.amendSha.empty();
    label(dc,{x,y,end-u(90),y+u(35)},editing?L"修改最近提交":L"没有本地更改",cleanFont,ink);
    label(dc,{x,y+u(36),end-u(80),y+u(60)},editing?L"在左侧编辑提交说明，本次不会改动文件。":
        L"此仓库没有未提交的更改。接下来，你可以执行以下操作。",compactFont,muted);
    drawPaperStack(h,dc,end-u(73),y);
    int row=panel.first;
    for(auto& item:localView.suggestions) {
        bool primary=item.button==EMPTY_ACTION;
        int mid=row+panel.height/2;
        auto bg=primary?highlight:surface;
        auto edge=primary?(dark?RGB(49,82,120):RGB(176,207,244)):border();
        int last=row+panel.height;
        auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCPenColor(dc,edge);SetDCBrushColor(dc,bg);
        RoundRect(dc,x,row,end,last+1,u(8),u(8));
        SelectObject(dc,pen);SelectObject(dc,brush);
        if(!primary && item.button!=TOOL_EDITOR) {
            fill(dc,{x+1,row-u(4),end-1,row+u(4)},surface);
            fill(dc,{x,row-u(4),x+1,row+u(4)},edge);
            fill(dc,{end-1,row-u(4),end,row+u(4)},edge);
            fill(dc,{x,row,end,row+1},edge);
        }
        glyph(dc,item.icon,x+u(16),mid-u(12),u(24),primary?accent:muted);
        int limit=end-panel.button-u(30);
        label(dc,{x+u(56),mid-u(23),panel.titleEnd(h,item.button==TOOL_EDITOR),mid-u(1)},item.title,compactBold,ink);
        drawShortcut(h,dc,{x+u(56),mid+u(1),limit,mid+u(23)},item.subtitle);
        row=last+(primary?panel.gap:0);
    }
}
