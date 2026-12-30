// Only the Changes view can reveal a file. A historical path may now
// identify a different file, so snapshots offer just a copy action.
std::wstring BinaryPreview::sizeLabel(const char* key) const {
    if(!data.contains(key))return L"不存在";
    return data.at(key).is_number()?pictureSize(data.at(key).get<unsigned long long>()):L"未知";
}
void BinaryPreview::layout(HWND h,int x,int y,int width,int height,bool active) const {
    auto u=[&](int n){return px(h,n);};
    auto reveal=GetDlgItem(h,BINARY_REVEAL);
    if(!ready() || width<=0 || height<=0) {
        for(int id:{BINARY_VIEW,BINARY_COPY,BINARY_REVEAL})
            if(auto control=GetDlgItem(h,id))ShowWindow(control,SW_HIDE);
        return;
    }
    int card=std::clamp(width-u(18),1,u(380)),left=x+(width-card)/2;
    bool disk=reveal && !localLog && !localView.stash && data.contains("after");
    bool stacked=disk && card<u(256);
    int gap=u(8),button=u(28),actions=(button+gap)*(stacked?2:1);
    int panel=std::clamp(height-actions-u(6),1,u(210));
    int top=y+std::max(0,(height-panel-actions)*2/5);
    auto place=[&](int id,int l,int t,int w,int size) {
        auto control=GetDlgItem(h,id);
        MoveWindow(control,l,t,w,size,TRUE);
        ShowWindow(control,SW_SHOWNA);
        InvalidateRect(control,nullptr,FALSE);
    };
    auto title=data.value("large",false)?L"文件超过 2 MiB":L"二进制文件";
    set(h,BINARY_VIEW,std::wstring(title)+L"    "+wide(data.value("path",""))+
        L"    变更前 "+sizeLabel("before")+L"    变更后 "+sizeLabel("after"));
    place(BINARY_VIEW,left,top,card,panel);
    int row=top+panel+gap;
    int group=std::min(card,u(294)),start=x+(width-group)/2;
    if(disk) {
        int first=stacked?group:(group-gap)*43/100;
        place(BINARY_COPY,start,row,first,button);
        place(BINARY_REVEAL,stacked?start:start+first+gap,stacked?row+button+gap:row,
              stacked?group:group-first-gap,button);
    } else {
        if(reveal)ShowWindow(reveal,SW_HIDE);
        int copy=std::min(card,u(144));
        place(BINARY_COPY,x+(width-copy)/2,row,copy,button);
    }
    enabled(h,BINARY_COPY,active);
}
void BinaryPreview::draw(HWND h,const DRAWITEMSTRUCT& d) const {
    auto dc=d.hDC;
    fill(dc,d.rcItem,surface);
    if(!ready())return;
    auto u=[&](int n){return px(h,n);};
    int w=d.rcItem.right,height=d.rcItem.bottom,mid=w/2;
    bool large=data.value("large",false);
    auto& font=uiFonts(h);
    int y=0;
    if(height>=u(196)) {
        using namespace Gdiplus;
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(float(mid-u(24)),0.f);
        g.ScaleTransform(u(48)/48.f,u(48)/48.f);
        SolidBrush bg(rgb(highlight));g.FillEllipse(&bg,0,0,48,48);
        Pen pen(rgb(accent),1.7f);pen.SetLineJoin(LineJoinRound);
        Point file[]={{13,37},{13,10},{27,10},{35,18},{35,37},{13,37}};
        g.DrawLines(&pen,file,6);g.DrawLine(&pen,27,10,27,18);g.DrawLine(&pen,27,18,35,18);
        for(int row=0;row<2;++row)for(int col=0;col<3;++col) {
            int left=17+col*5,top=21+row*7;
            if((row+col)%2)g.DrawLine(&pen,left+1,top,left+1,top+4);
            else g.DrawRectangle(&pen,left,top,2,4);
        }
        y=u(54);
    }
    auto heading=large?std::wstring(L"文件超过 2 MiB"):L"二进制文件 · "+wide(data.value("kind",""));
    label(dc,{0,y,w,y+u(26)},heading,font.heading,ink,DT_CENTER);
    y+=u(26);
    bool both=data.contains("before") && data.contains("after");
    if(height-y>=u(98)) {
        label(dc,{0,y,w,y+u(22)},large?L"已跳过文本预览":L"无法逐行比较此文件",font.compactFont,muted,DT_CENTER);
        y+=u(28);
    }
    bool change=both && data.at("before").is_number() && data.at("after").is_number() && height-y>=u(68);
    int bottom=height-(change?u(30):0);
    if(bottom<=y)return;
    fill(dc,{0,y,w,bottom},canvas);
    fill(dc,{mid,y+u(7),mid+1,bottom-u(7)},border());
    auto side=[&](const char* key,int left,int right,const wchar_t* caption) {
        auto value=sizeLabel(key);
        int line=bottom-y>=u(40)?(y+bottom)/2:y;
        if(line>y)label(dc,{left,y,right,line},caption,font.smallFont,muted,DT_CENTER);
        label(dc,{left,line,right,bottom},value,font.compactBold,data.contains(key)?ink:muted,DT_CENTER);
    };
    side("before",0,mid,L"变更前");side("after",mid+1,w,L"变更后");
    if(change)label(dc,{0,bottom,w,height},sizeChange(data.value("before",0ULL),data.value("after",0ULL)),
                    font.compactBold,ink,DT_CENTER);
}
void BinaryPreview::command(HWND h,int id,int status) const {
    if(!ready() || !IsWindowVisible(GetDlgItem(h,id)) || !IsWindowEnabled(GetDlgItem(h,id)))return;
    auto path=data.value("path","");
    if(id==BINARY_COPY) {
        set(h,status,Reader::copyUnicode(h,wide(path))?L"已复制仓库相对路径":L"无法写入剪贴板，请重试");
    } else if(id==BINARY_REVEAL && !localLog && !localView.stash && data.contains("after")) {
        auto target=fileTarget(ITEMS,int(send(h,ITEMS,LB_GETCURSEL)));
        if(target.valid() && target.gitPath()==path)target.perform(h,FILE_REVEAL);
        else set(h,status,L"无法定位当前文件，请刷新后重试");
    }
}
