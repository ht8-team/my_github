// Leave native button state, accessibility, default-button handling and
// keyboard navigation intact. Paint push buttons and checks in the app palette.
LRESULT CALLBACK dialogButton(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(msg!=WM_PAINT && msg!=WM_PRINTCLIENT) {
        auto result=DefSubclassProc(item,msg,w,l);
        if(msg==BM_SETCHECK || msg==BM_SETSTATE || msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==WM_ENABLE)
            InvalidateRect(item,nullptr,FALSE);
        return result;
    }
    PAINTSTRUCT paint{};
    HDC dc=msg==WM_PAINT?BeginPaint(item,&paint):(HDC)w;
    RECT r{};GetClientRect(item,&r);
    auto caption=text(GetParent(item),GetDlgCtrlID(item));
    auto type=GetWindowLongPtrW(item,GWL_STYLE)&BS_TYPEMASK;
    auto state=SendMessageW(item,BM_GETSTATE,0,0);
    bool active=IsWindowEnabled(item);
    bool radio=type==BS_AUTORADIOBUTTON;
    bool check=type==BS_AUTOCHECKBOX || radio;
    bool primary=type==BS_DEFPUSHBUTTON || (check && (state&BST_CHECKED));
    bool focus=GetFocus()==item;
    int unit=MulDiv(15,GetDpiForWindow(item),96);
    auto box=r;
    if(check){box.top=(r.bottom-unit)/2;box.bottom=box.top+unit;box.right=unit;}
    auto bg=!active?canvas:primary?RGB(9,105,218):state&BST_PUSHED?highlight:surface;
    auto brush=CreateSolidBrush(bg);
    auto pen=CreatePen(PS_SOLID,1,primary?accent:muted);
    auto originalBrush=SelectObject(dc,brush),originalPen=SelectObject(dc,pen);
    FillRect(dc,&r,paper);
    if(radio)Ellipse(dc,box.left,box.top,box.right,box.bottom);
    else RoundRect(dc,box.left,box.top,box.right,box.bottom,unit/2,unit/2);
    if(radio && (state&BST_CHECKED)) {
        auto dot=CreateSolidBrush(surface);
        auto previous=SelectObject(dc,dot);
        InflateRect(&box,-unit/4,-unit/4);
        Ellipse(dc,box.left,box.top,box.right,box.bottom);
        SelectObject(dc,previous);DeleteObject(dot);
    } else if(check && (state&BST_CHECKED)) {
        auto tick=CreatePen(PS_SOLID,2,active?RGB(255,255,255):muted);
        SelectObject(dc,tick);MoveToEx(dc,unit/4,box.top+unit/2,nullptr);
        LineTo(dc,unit*2/5,box.top+unit*3/4);LineTo(dc,unit*4/5,box.top+unit/4);
        SelectObject(dc,pen);DeleteObject(tick);
    }
    SelectObject(dc,originalBrush);SelectObject(dc,originalPen);
    DeleteObject(brush);DeleteObject(pen);
    if(check)r.left=unit*3/2;
    auto old=SelectObject(dc,(HFONT)SendMessageW(item,WM_GETFONT,0,0));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,!active?muted:primary && !check?RGB(255,255,255):ink);
    DrawTextW(dc,caption.c_str(),-1,&r,DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX|(check?DT_LEFT:DT_CENTER));
    SelectObject(dc,old);
    if(focus && !(SendMessageW(item,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)){
        InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);
    }
    if(msg==WM_PAINT)EndPaint(item,&paint);
    return 0;
}
LRESULT CALLBACK dialogColors(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(msg==WM_CTLCOLORDLG)return (LRESULT)paper;
    if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLOREDIT || msg==WM_CTLCOLORBTN || msg==WM_CTLCOLORLISTBOX) {
        int id=GetDlgCtrlID((HWND)l);
        SetTextColor((HDC)w,id==LOGIN_TITLE || id==ROUTE_TITLE?accent:id==INFO?muted:ink);
        SetBkColor((HDC)w,surface);
        return (LRESULT)paper;
    }
    return DefSubclassProc(h,msg,w,l);
}
void styleDialog(HWND h) {
    BOOL useDark=dark;
    DwmSetWindowAttribute(h,20,&useDark,sizeof useDark);
    SetWindowSubclass(h,dialogColors,1,0);
    for(auto item=GetWindow(h,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT)) {
        wchar_t type[40]{};
        GetClassNameW(item,type,40);
        if(_wcsicmp(type,L"Button")==0) {
            auto style=GetWindowLongPtrW(item,GWL_STYLE)&BS_TYPEMASK;
            if(style==BS_PUSHBUTTON || style==BS_DEFPUSHBUTTON || style==BS_AUTOCHECKBOX || style==BS_AUTORADIOBUTTON)
                SetWindowSubclass(item,dialogButton,1,0);
        }
    }
}
