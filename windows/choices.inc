// Keep the native dropdown, item strings, keyboard handling and accessibility.
// Only the closed face and owner-drawn list rows use the application palette.
namespace choices {
std::wstring caption(HWND box,int index) {
    if(index<0)return {};
    auto size=SendMessageW(box,CB_GETLBTEXTLEN,index,0);
    if(size<0)return {};
    std::wstring value(size_t(size)+1,L'\0');
    auto copied=SendMessageW(box,CB_GETLBTEXT,index,LPARAM(value.data()));
    value.resize(copied<0?0:size_t(copied));
    return value;
}
void font(HWND box,HDC dc) {
    auto face=HFONT(SendMessageW(box,WM_GETFONT,0,0));
    if(face)SelectObject(dc,face);
}
void fitPopup(HWND box) {
    RECT r{};GetWindowRect(box,&r);
    MONITORINFO monitor{sizeof monitor};
    if(!GetMonitorInfoW(MonitorFromWindow(box,MONITOR_DEFAULTTONEAREST),&monitor))return;
    int width=r.right-r.left,limit=std::max(width,int(monitor.rcWork.right-r.left));
    auto dc=GetDC(box);
    if(!dc)return;
    auto saved=SaveDC(dc);
    font(box,dc);
    int count=int(SendMessageW(box,CB_GETCOUNT,0,0));
    for(int i=0;i<count && width<limit;++i) {
        auto name=caption(box,i);
        SIZE size{};
        if(GetTextExtentPoint32W(dc,name.c_str(),int(name.size()),&size))
            width=std::max(width,int(size.cx)+px(box,24)+GetSystemMetricsForDpi(SM_CXVSCROLL,GetDpiForWindow(box)));
    }
    RestoreDC(dc,saved);ReleaseDC(box,dc);
    SendMessageW(box,CB_SETDROPPEDWIDTH,std::min(width,limit),0);
}
constexpr UINT format=DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX;
void drawCaption(HWND box,HDC dc,RECT r,const std::wstring& value) {
    // Keep the complete string for native accessibility and type-ahead.
    // Only the generated trailing count is laid out separately.
    if(GetDlgCtrlID(box)==FILTER_GROUP && !scrollbars::useSystem) {
        auto split=value.rfind(L"  (");
        if(split!=value.npos && value.ends_with(L")")) {
            auto count=value.substr(split+3,value.size()-split-4);
            SIZE size{};
            if(GetTextExtentPoint32W(dc,count.c_str(),int(count.size()),&size)) {
                auto previous=SetTextColor(dc,muted);
                DrawTextW(dc,count.c_str(),-1,&r,format|DT_RIGHT);
                SetTextColor(dc,previous);
                r.right-=size.cx+px(box,12);
                DrawTextW(dc,value.c_str(),int(split),&r,format);
                return;
            }
        }
    }
    DrawTextW(dc,value.c_str(),-1,&r,format);
}
void draw(const DRAWITEMSTRUCT& item) {
    bool closed=(item.itemState&ODS_COMBOBOXEDIT)!=0;
    if(closed && !scrollbars::useSystem)return;
    HWND box=item.hwndItem;
    HDC dc=item.hDC;
    auto saved=SaveDC(dc);
    auto r=item.rcItem;
    bool selected=(item.itemState&ODS_SELECTED)!=0;
    auto bg=selected?highlight:surface,fg=selected?accent:ink;
    if(scrollbars::useSystem) {
        bg=GetSysColor(selected?COLOR_HIGHLIGHT:COLOR_WINDOW);
        fg=GetSysColor((item.itemState&ODS_DISABLED)?COLOR_GRAYTEXT:selected?COLOR_HIGHLIGHTTEXT:COLOR_WINDOWTEXT);
    }
    SetDCBrushColor(dc,bg);
    FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
    if(!closed && selected && !scrollbars::useSystem) {
        RECT stripe=r;stripe.right=stripe.left+px(box,3);
        SetDCBrushColor(dc,blue);FillRect(dc,&stripe,HBRUSH(GetStockObject(DC_BRUSH)));
    }
    font(box,dc);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,fg);
    InflateRect(&r,-px(box,closed?2:10),0);
    drawCaption(box,dc,r,caption(box,int(item.itemID)));
    if(scrollbars::useSystem && (item.itemState&ODS_FOCUS))DrawFocusRect(dc,&item.rcItem);
    RestoreDC(dc,saved);
}
LRESULT CALLBACK face(HWND box,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(scrollbars::useSystem || (msg!=WM_PAINT && msg!=WM_PRINTCLIENT && msg!=WM_PRINT)) {
        auto result=DefSubclassProc(box,msg,w,l);
        switch(msg) {
        case WM_SETFOCUS:case WM_KILLFOCUS:case WM_ENABLE:case WM_KEYDOWN:case WM_CHAR:
        case CB_SETCURSEL:case CB_RESETCONTENT:case CB_SHOWDROPDOWN:case WM_MOUSEWHEEL:
            if(IsWindow(box))InvalidateRect(box,nullptr,FALSE);
        }
        return result;
    }
    PAINTSTRUCT paint{};
    HDC dc=msg==WM_PAINT?BeginPaint(box,&paint):HDC(w);
    auto save=SaveDC(dc);
    RECT r{};GetClientRect(box,&r);FillRect(dc,&r,paper);
    auto u=[&](int n){return px(box,n);};
    bool open=SendMessageW(box,CB_GETDROPPEDSTATE,0,0)!=0;
    bool active=IsWindowEnabled(box);
    RECT frame=r;InflateRect(&frame,-1,-1);
    inputFrame(box,dc,frame,active && (GetFocus()==box || open));
    auto value=caption(box,int(SendMessageW(box,CB_GETCURSEL,0,0)));
    if(value.empty() && !active && GetDlgCtrlID(box)==ACCOUNTS)
        value=GetDlgItem(GetParent(box),DAV_UPLOAD)?L"下载后选择账号":L"解密后选择账号";
    int x=r.right-u(16),y=r.bottom/2,dy=u(2)*(open?-1:1);
    r.left+=u(10);r.right-=u(32);
    font(box,dc);SetTextColor(dc,active?ink:muted);SetBkMode(dc,TRANSPARENT);
    drawCaption(box,dc,r,value);
    auto pen=CreatePen(PS_SOLID,u(1),active && open?accent:muted);
    SelectObject(dc,pen);
    POINT arrow[]={{x-u(4),y-dy},{x,y+dy},{x+u(4),y-dy}};
    Polyline(dc,arrow,3);
    RestoreDC(dc,save);DeleteObject(pen);
    if(msg==WM_PAINT)EndPaint(box,&paint);
    return 0;
}
void attach(HWND dialog,HWND box) {
    int id=GetDlgCtrlID(box);
    RECT desired{0,0,0,id==PROXY_MODE || id==ACCOUNTS?22L:18L};
    MapDialogRect(dialog,&desired);
    SendMessageW(box,CB_SETITEMHEIGHT,0,px(box,30));
    // Match the edit's outer bounds, including the native combo's edges.
    RECT r{};GetWindowRect(box,&r);
    int current=int(SendMessageW(box,CB_GETITEMHEIGHT,WPARAM(-1),0));
    int field=current+desired.bottom-(r.bottom-r.top);
    if(field>0)SendMessageW(box,CB_SETITEMHEIGHT,WPARAM(-1),field);
    COMBOBOXINFO info{sizeof info};
    if(GetComboBoxInfo(box,&info) && info.hwndList)
        SetWindowSubclass(info.hwndList,scrollbars::frames,1,0);
    SetWindowSubclass(box,face,1,0);
}
}
