// The preview and its commands belong to one window. A pull comparison has
// its own snapshot and cannot switch the main window's working directory.
void ModulePreview::layout(HWND h,int x,int y,int width,int height,bool mainWindow) const {
    auto u=[&](int n){return px(h,n);};
    auto place=[&](int id,int left,int top,int w,int size,bool show) {
        auto control=GetDlgItem(h,id);
        if(!control)return;
        if(show)MoveWindow(control,left,top,std::max(w,1),std::max(size,1),TRUE);
        ShowWindow(control,show?SW_SHOWNA:SW_HIDE);
    };
    if(!ready() || width<=0 || height<=0) {
        for(int id=MODULE_VIEW;id<=MODULE_WEB;++id)place(id,0,0,0,0,false);
        return;
    }
    int card=std::min(u(470),std::max(1,width-u(18)));
    int left=x+(width-card)/2,gap=u(8),half=(card-gap)/2;
    bool open=mainWindow && data.contains("target") && !localView.merging();
    bool web=data.contains("repo");
    int button=std::min(u(29),std::max(u(18),height/8));
    int actions=button+gap+((open || web)?button+gap:0);
    int panel=std::min(u(198),std::max(1,height-actions-u(6)));
    int top=y+std::max(0,(height-panel-actions)/3);
    place(MODULE_VIEW,left,top,card,panel,true);
    InvalidateRect(GetDlgItem(h,MODULE_VIEW),nullptr,FALSE);
    int row=top+panel+gap;
    bool compact=half<u(108);
    set(h,MODULE_BEFORE,compact?L"复制旧 SHA":L"复制原提交 SHA");
    set(h,MODULE_AFTER,compact?L"复制新 SHA":L"复制新提交 SHA");
    place(MODULE_BEFORE,left,row,half,button,!data.value("before","").empty());
    place(MODULE_AFTER,left+half+gap,row,half,button,!data.value("after","").empty());
    row+=button+gap;
    place(MODULE_OPEN,left,row,web?half:card,button,open);
    place(MODULE_WEB,open?left+half+gap:left,row,open?half:card,button,web);
}
void ModulePreview::draw(HWND h,const DRAWITEMSTRUCT& d) const {
    auto dc=d.hDC;
    auto u=[&](int n){return px(h,n);};
    int w=d.rcItem.right,height=d.rcItem.bottom;
    fill(dc,d.rcItem,surface);
    if(!ready())return;
    auto from=data.value("before",""),to=data.value("after","");
    bool work=data.value("working",false),missing=work && !data.contains("target") && !data.value("removed",false);
    bool dirty=data.value("modified",false),untracked=data.value("untracked",false);
    auto title=missing?L"无法读取子模块":data.value("removed",false)?L"移除子模块":from.empty()?L"添加子模块":
        from==to?L"子模块提交未变":L"更新子模块";
    int gap=u(8),half=(w-gap)/2;
    bool shortPane=height<u(163);
    int top=shortPane?u(25):u(66),end=std::max(top+u(22),height-(shortPane?u(26):u(60)));
    glyph(dc,CLONE_FORK,0,u(2),u(20),accent);
    label(dc,{u(26),0,w,u(24)},title,uiFonts(h).heading,ink);
    if(!shortPane)label(dc,{0,u(25),w,u(52)},wide(data.value("repo",data.value("path",""))),uiFonts(h).bodyFont,muted);
    auto side=[&](int left,const wchar_t* caption,const std::string& sha) {
        auto right=left+half;
        fill(dc,{left,top,right,end},border());
        fill(dc,{left+1,top+1,right-1,end-1},canvas);
        int mid=(top+end)/2;
        bool two=end-top>=u(43);
        if(two)label(dc,{left,top,right,mid},caption,uiFonts(h).smallFont,muted,DT_CENTER);
        label(dc,{left,two?mid:top,right,end},sha.empty()?L"—":wide(sha.substr(0,half<u(108)?7:12)),
              uiFonts(h).mono,sha.empty()?muted:ink,DT_CENTER);
    };
    side(0,L"原提交",from);side(half+gap,L"新提交",to);
    std::wstring note=missing?L"请确认子仓库已在本机检出":data.value("removed",false)?L"父仓库已移除此引用":
        !work?L"显示父仓库记录的提交":data.value("unknown",false)?L"无法读取子仓库的文件状态":
        dirty && untracked?L"子仓库有未提交的修改和未跟踪文件":dirty?L"子仓库有未提交的修改":
        untracked?L"子仓库有未跟踪文件":L"子仓库工作区干净";
    label(dc,{0,end+u(2),w,end+u(26)},note,uiFonts(h).compactBold,(dirty || untracked || missing)?accent:ink);
    if(!shortPane)label(dc,{0,end+u(26),w,height},work && (dirty || untracked)?
        L"请先在子仓库提交文件，再更新父仓库引用。":!work?L"此处不包含子仓库当前的文件更改。":
        L"父仓库只记录子模块的提交号。",uiFonts(h).smallFont,muted);
}
void ModulePreview::command(HWND h,int id,int status) const {
    if(!ready() || !IsWindowVisible(GetDlgItem(h,id)))return;
    if(id==MODULE_WEB && data.contains("repo")) {
        if(!browser(h,"https://github.com/"+data.value("repo","")))set(h,status,L"无法打开浏览器");
    } else if(id==MODULE_BEFORE || id==MODULE_AFTER) {
        auto sha=data.value(id==MODULE_BEFORE?"before":"after","");
        if(!sha.empty())set(h,status,Reader::copyUnicode(h,wide(sha))?L"已复制完整提交号    "+wide(sha):L"无法写入剪贴板，请重试");
    }
}
