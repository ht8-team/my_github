// Keep each side independently elidable. A short name gives its unused
// space to the longer path, and both search highlights keep source offsets.
void previewPaths(HWND h,HDC dc,RECT box,const std::wstring& oldPath,const std::wstring& name,
                  COLORREF fg,COLORREF secondary,HFONT font,int index=-1,bool focused=false,
                  const ChangeList& search=changeList,const ChangeList& previous=changeList) {
    if(!oldPath.empty()) {
        int arrow=px(h,21),room=int(box.right-box.left)-arrow;
        int first=labelWidth(dc,oldPath,font),last=labelWidth(dc,name,font);
        if(room>px(h,24)) {
            int split=box.left+std::min(first,std::max(room/2,room-last));
            pathLabel(dc,{box.left,box.top,split,box.bottom},oldPath,fg,secondary,font,
                      index<0?nullptr:h,index,focused,previous);
            label(dc,{split,box.top,split+arrow,box.bottom},L"→",uiFonts(h).compactBold,secondary,DT_CENTER);
            box.left=split+arrow;
        }
    }
    pathLabel(dc,box,name,fg,secondary,font,index<0?nullptr:h,index,focused,search);
}
void previewPath(HWND h,HDC dc,RECT box,const Json& row,COLORREF fg,COLORREF secondary,HFONT font) {
    previewPaths(h,dc,box,wide(row.value("oldPath","")),wide(row.value("title","")),fg,secondary,font);
}
void drawMove(HWND h,const DRAWITEMSTRUCT& item,const Json& files) {
    auto dc=item.hDC;auto r=item.rcItem;
    fill(dc,r,surface);
    auto row=unchangedMove(h,files);
    if(!row)return;
    auto u=[&](int n){return px(h,n);};
    bool copy=row->value("kind","")=="复制";
    int mid=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
    int half=std::max(0,std::min(u(220),int(r.right-r.left)/2-u(16)));
    bool compactHeight=r.bottom-r.top<u(188);
    if(!compactHeight) {
        using namespace Gdiplus;
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(float(mid-u(25)),float(y-u(91)));
        g.ScaleTransform(u(50)/50.f,u(50)/50.f);
        SolidBrush bg(rgb(highlight));g.FillEllipse(&bg,0,0,50,50);
        Pen pen(rgb(accent),1.8f);
        pen.SetLineJoin(LineJoinRound);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
        if(copy) {
            g.DrawRectangle(&pen,20,20,16,18);
            Point source[]={{16,31},{13,31},{13,12},{29,12},{29,16}};g.DrawLines(&pen,source,5);
        } else {
            Point file[]={{25,37},{14,37},{14,12},{28,12},{35,19},{35,23}};
            g.DrawLines(&pen,file,6);g.DrawLine(&pen,28,12,28,19);g.DrawLine(&pen,28,19,35,19);
            g.DrawLine(&pen,23,31,39,31);g.DrawLine(&pen,34,26,39,31);g.DrawLine(&pen,34,36,39,31);
        }
    }
    if(compactHeight)y-=u(18);
    label(dc,{r.left,y-u(31),r.right,y-u(6)},copy?L"文件已复制":L"文件已重命名",uiFonts(h).heading,ink,DT_CENTER);
    label(dc,{r.left,y-u(5),r.right,y+u(15)},row->value("modeChanged",false)?
        L"文件内容未变，文件模式已更改":L"文件内容未变",uiFonts(h).compactFont,muted,DT_CENTER);
    int top=y+u(28),left=mid-half,right=mid+half;
    fill(dc,{left,top,right,top+u(60)},canvas);
    fill(dc,{left,top+u(30),right,top+u(30)+1},border());
    for(int i:{0,1}) {
        int line=top+i*u(30);
        label(dc,{left+u(10),line,left+u(57),line+u(30)},i?L"新路径":L"原路径",uiFonts(h).compactFont,muted);
        pathLabel(dc,{left+u(60),line,right-u(9),line+u(30)},wide(row->value(i?"title":"oldPath","")),
                  ink,muted,i?uiFonts(h).compactBold:uiFonts(h).compactFont);
    }
}
