// A single tracking tooltip follows the list row, never the selection.
// Resolve display text from the current projection only, without I/O on hover.
struct ListTips {
    HWND window=nullptr,list=nullptr;
    int index=-1;
    bool visible=false;
    TOOLINFOW tool{};
    std::wstring content;
    void init(HWND h) {
        window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE,TOOLTIPS_CLASSW,nullptr,
            WS_POPUP|TTS_NOPREFIX|TTS_ALWAYSTIP,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,
            h,nullptr,app,nullptr);
        if(!window)return;
        tool.cbSize=sizeof(tool);tool.hwnd=h;tool.uId=1;tool.uFlags=TTF_TRACK;
        tool.lpszText=content.data();
        SendMessageW(window,TTM_ADDTOOLW,0,(LPARAM)&tool);
    }
    void repaint() const {
        RECT bounds{};
        if(list && index>=0 && SendMessageW(list,LB_GETITEMRECT,index,(LPARAM)&bounds)!=LB_ERR)
            InvalidateRect(list,&bounds,FALSE);
    }
    void clear() {
        if(visible)SendMessageW(window,TTM_TRACKACTIVATE,FALSE,(LPARAM)&tool);
        visible=false;
        repaint();list=nullptr;index=-1;
    }
    static std::wstring describe(int id,int position) {
        if(!localMode || (id!=ITEMS && id!=LOG_FILES))return {};
        auto source=id==ITEMS?changeList.source(position):position;
        const auto& data=id==ITEMS?rows:localView.files;
        if(size_t(source)>=data.size())return {};
        const auto& row=data.at(source);
        auto value=id==ITEMS && localLog?historySubject(row):previewName(row);
        if(id==ITEMS && localLog) {
            value+=L"\r\n"+creditTip(row)+L"\r\n提交时间    "+commitTime(row)+L"    "+wide(row.value("sha",""));
            if(row.contains("onOrigin"))value+=row.at("onOrigin").get<bool>()?
                L"\r\n已包含在 origin 跟踪分支中":L"\r\n未包含在 origin 跟踪分支中，请先抓取或推送";
            if(auto tags=localView.commitTags(row)) {
                if(auto count=localView.pendingCount(*tags))
                    value+=L"\r\n"+displayCount(count)+L" 个标签待发布到 origin";
                auto count=std::min<size_t>(6,tags->size());
                for(size_t i=0;i<count && value.size()<2048;++i) {
                    const auto& tag=tags->at(i);
                    value+=tag.value("annotated",false)?L"\r\n附注标签  ":L"\r\n轻量标签  ";
                    value+=wide(tag.value("name",""));
                    if(localView.pendingTag(tag))value+=L"    ↑ 待发布";
                }
                if(count<tags->size())value+=L"\r\n另有 "+displayCount(tags->size()-count)+L" 个标签，点击提交详情中的标签查看";
            }
        } else {
            auto group=row.value("group","");
            if(id==ITEMS)group=row.value("staged",false)?"已暂存":"工作区";
            value+=L"\r\n"+wide(row.value("kind",""));
            if(row.contains("oldPath")) {
                value+=L"    ·    相似度 "+displayCount(row.value("similarity",0))+L"%";
                value+=row.value("contentChanged",true)?L"    ·    内容已修改":L"    ·    内容未变";
                if(row.value("modeChanged",false))value+=L"    ·    文件模式已更改";
            }
            if(!group.empty())value+=L"    ·    "+wide(group);
        }
        if(value.size()>2048) {
            value.resize(IS_HIGH_SURROGATE(value[2047])?2047:2048);
            value+=L"…";
        }
        return value;
    }
    void show(HWND item,int row,POINT at,std::wstring custom={}) {
        if(!window || !IsWindowVisible(item))return;
        content=custom.empty()?describe(GetDlgCtrlID(item),row):std::move(custom);
        if(content.empty())return;
        tool.lpszText=content.data();
        auto h=GetParent(item);
        SendMessageW(window,TTM_SETMAXTIPWIDTH,0,px(h,460));
        SendMessageW(window,TTM_UPDATETIPTEXTW,0,(LPARAM)&tool);
        ClientToScreen(item,&at);
        SendMessageW(window,TTM_TRACKPOSITION,0,MAKELPARAM(at.x,at.y+px(h,16)));
        SendMessageW(window,TTM_TRACKACTIVATE,TRUE,(LPARAM)&tool);
        visible=true;
    }
    bool input(HWND item,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_GETDLGCODE && (w==VK_F1 || (visible && w==VK_ESCAPE)))return true;
        if(msg==WM_KEYDOWN && w==VK_F1) {
            clear();
            int row=int(SendMessageW(item,LB_GETCURSEL,0,0));
            RECT rect{};
            if(row>=0 && SendMessageW(item,LB_GETITEMRECT,row,(LPARAM)&rect)!=LB_ERR) {
                list=item;index=row;
                show(item,row,{px(item,18),rect.bottom});
            }
            return true;
        }
        if(msg==WM_KEYDOWN && w==VK_ESCAPE && visible){clear();return true;}
        if(msg==WM_MOUSEMOVE || msg==WM_MOUSEHOVER) {
            POINT pt{short(LOWORD(l)),short(HIWORD(l))};
            auto hit=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
            RECT rect{};
            int row=LOWORD(hit);
            if(HIWORD(hit) || SendMessageW(item,LB_GETITEMRECT,row,(LPARAM)&rect)==LB_ERR ||
               !PtInRect(&rect,pt) || (w&MK_LBUTTON)) {clear();return false;}
            if(list!=item || index!=row) {
                clear();list=item;index=row;repaint();
                TRACKMOUSEEVENT track{sizeof track,TME_HOVER|TME_LEAVE,item,500};
                TrackMouseEvent(&track);
            } else if(msg==WM_MOUSEHOVER && !visible)show(item,row,pt);
        } else if(item==list && (msg==WM_MOUSELEAVE || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN ||
                  msg==WM_KEYDOWN || msg==WM_KILLFOCUS || msg==WM_MOUSEWHEEL || msg==WM_VSCROLL ||
                  msg==LB_SETTOPINDEX || msg==LB_RESETCONTENT || msg==LB_SETCURSEL || msg==WM_ENABLE ||
                  msg==WM_SIZE || msg==WM_SHOWWINDOW || msg==WM_DESTROY))clear();
        return false;
    }
} listTips;
