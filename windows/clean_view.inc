// A filtered-out worktree still has changes. Keep it visually distinct
// from the clean worktree and the multi-file selection.
void drawEmptyFilter(HWND h,HDC dc,RECT area) {
    auto u=[&](int n){return px(h,n);};
    fill(dc,area,surface);
    int x=(area.left+area.right)/2,y=(area.top+area.bottom)/2;
    {
        using namespace Gdiplus;
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(float(x),float(y-u(69)));
        float scale=u(100)/100.f;g.ScaleTransform(scale,scale);
        SolidBrush paper(rgb(surface)),wash(rgb(highlight));
        Pen edge(rgb(dark?RGB(89,119,151):RGB(141,173,208)),1.5f),glass(rgb(accent),2.5f);
        edge.SetLineJoin(LineJoinRound);glass.SetEndCap(LineCapRound);
        g.FillEllipse(&wash,-65,26,130,10);
        Point page[]={{-34,-35},{5,-35},{22,-18},{22,29},{-34,29}};
        g.FillPolygon(&paper,page,5);g.DrawPolygon(&edge,page,5);
        Point fold[]={{5,-35},{5,-18},{22,-18}};
        g.DrawLines(&edge,fold,3);
        for(int row:{-10,-1,8,17})g.DrawLine(&edge,-24,row,row==17?-7:10,row);
        g.FillEllipse(&paper,1,-6,34,34);g.DrawEllipse(&glass,1,-6,34,34);
        g.DrawLine(&glass,30,23,42,35);
        g.DrawLine(&edge,10,11,26,11);
        for(auto p:{Point(-52,6),Point(42,-18)}) {
            g.DrawLine(&edge,p.X-4,p.Y,p.X+4,p.Y);g.DrawLine(&edge,p.X,p.Y-4,p.X,p.Y+4);
        }
    }
    int left=area.left+u(16),right=area.right-u(16);
    label(dc,{left,y-u(24),right,y+u(4)},L"没有匹配的文件",uiFonts(h).heading,ink,DT_CENTER);
    auto filters=changeList.caption();
    if(!changeList.query.empty()) {
        if(!filters.empty())filters+=L"   ·   ";
        filters+=L"路径 “"+text(h,CF_QUERY)+L"”";
    }
    label(dc,{left,y+u(6),right,y+u(28)},filters,uiFonts(h).compactFont,ink,DT_CENTER);
    auto hint=changeList.hidden?L"仍有 "+displayCount(changeList.hidden)+L" 项变更已勾选，可在左侧查看。":
        std::wstring(L"试试其他路径，或调整筛选条件。");
    label(dc,{left,y+u(29),right,y+u(51)},hint,uiFonts(h).compactFont,muted,DT_CENTER);
}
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
    if(pos==hint.npos){label(dc,r,hint,uiFonts(h).compactFont,muted);return;}
    auto keys=hint.substr(pos+4);
    int width=labelWidth(dc,keys,uiFonts(h).compactFont)+u(12);
    auto path=hint.substr(0,pos);
    int available=r.right-r.left-width-u(9);
    auto fits=[&]{return labelWidth(dc,path,uiFonts(h).compactFont)<=available;};
    if(!fits()) {
        auto sep=path.find(L"  ›  ");
        if(sep!=path.npos)path.erase(0,sep+5);
    }
    if(!fits()) {
        if(keys==L"Ctrl+Shift+F")path=L"资源管理器";
        if(keys==L"Ctrl+Shift+A")path=L"打开编辑器";
        if(keys==L"Ctrl+Shift+G")path=L"查看仓库";
    }
    int left=std::min<int>(r.left+labelWidth(dc,path,uiFonts(h).compactFont)+u(9),r.right-width);
    label(dc,{r.left,r.top,left-u(6),r.bottom},path,uiFonts(h).compactFont,muted);
    int mid=(r.top+r.bottom)/2;
    auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCPenColor(dc,border());SetDCBrushColor(dc,canvas);
    int half=std::min<int>((r.bottom-r.top)/2,std::max(u(9),uiFonts(h).metrics.compact/2+u(1)));
    RoundRect(dc,left,mid-half,left+width,mid+half+1,u(6),u(6));
    SelectObject(dc,pen);SelectObject(dc,brush);
    label(dc,{left,r.top,left+width,r.bottom},keys,uiFonts(h).compactFont,ink,DT_CENTER);
}
void drawCleanView(HWND h,HDC dc,const SuggestionLayout& panel) {
    auto u=[&](int n){return px(h,n);};
    int x=panel.left,y=panel.top,end=panel.right;
    bool editing=!localView.amendSha.empty();
    label(dc,{x,y,end-u(90),y+u(35)},localView.detached?L"正在查看历史版本":editing?L"修改最近提交":L"没有本地更改",uiFonts(h).cleanFont,ink);
    label(dc,{x,y+u(36),end-u(80),y+u(60)},localView.detached?L"当前不在分支上。要继续开发，请从此提交新建分支。":editing?L"在左侧编辑提交说明，本次不会改动文件。":
        L"此仓库没有未提交的更改。接下来，你可以执行以下操作。",uiFonts(h).compactFont,muted);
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
        label(dc,{x+u(56),mid-u(23),panel.titleEnd(h,item.button==TOOL_EDITOR),mid-u(1)},item.title,uiFonts(h).compactBold,ink);
        drawShortcut(h,dc,{x+u(56),mid+u(1),limit,mid+u(23)},item.subtitle);
        row=last+(primary?panel.gap:0);
    }
}

// Independent vector illustration. The center page stays upright while the
// side pages fan out, so the shape is legible even in a narrow workspace.
void drawSelectedFiles(HWND h,HDC dc,RECT area) {
    using namespace Gdiplus;
    auto u=[&](int n){return px(h,n);};
    fill(dc,area,surface);
    int x=(area.left+area.right)/2,y=(area.top+area.bottom)/2;
    {
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(float(x),float(y-u(20)));
        float scale=std::min(float(u(180))/180.f,float(area.right-area.left-16)/260.f);
        g.ScaleTransform(scale,scale);
        SolidBrush paper(rgb(surface)),wash(rgb(dark?RGB(30,46,65):RGB(238,246,255)));
        Pen edge(rgb(dark?RGB(72,103,138):RGB(155,190,225)),1.5f),mark(rgb(accent),2.f);
        edge.SetLineJoin(LineJoinRound);mark.SetLineJoin(LineJoinRound);
        mark.SetStartCap(LineCapRound);mark.SetEndCap(LineCapRound);
        g.FillEllipse(&wash,-94,36,188,14);
        for(int side:{-1,1,0}) {
            auto state=g.Save();
            g.TranslateTransform(float(43*side),side?0.f:-8.f);
            g.RotateTransform(float(side*17));
            Point page[]={{-30,-38},{13,-38},{30,-21},{30,38},{-30,38}};
            g.FillPolygon(side?&wash:&paper,page,5);
            auto pen=side?&edge:&mark;
            g.DrawPolygon(pen,page,5);
            Point fold[]={{13,-38},{13,-21},{30,-21}};
            g.DrawLines(pen,fold,3);
            g.DrawLine(&edge,-17,-6,15,-6);g.DrawLine(&edge,-17,4,10,4);
            g.DrawLine(&edge,-17,14,16,14);g.DrawLine(&edge,-17,24,1,24);
            g.Restore(state);
        }
        for(auto p:{Point(-101,-13),Point(89,-42),Point(-63,-57),Point(106,18)}) {
            g.DrawLine(&edge,p.X-4,p.Y,p.X+4,p.Y);g.DrawLine(&edge,p.X,p.Y-4,p.X,p.Y+4);
        }
    }
    label(dc,{area.left,y+u(44),area.right,y+u(72)},L"已选中 "+displayCount(changeList.marked.size())+
        L" 项变更",uiFonts(h).heading,ink,DT_CENTER);
    label(dc,{area.left,y+u(76),area.right,y+u(97)},L"空格切换勾选    ·    Ctrl+C 复制路径",uiFonts(h).compactFont,muted,DT_CENTER);
}
