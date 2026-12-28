// Native edit controls keep focus, keyboard navigation, accessibility and IME.
// Only the frame in the surrounding padding is painted by the parent.
void inputFrame(HWND owner,HDC dc,RECT rect,bool focus) {
    int dpi=GetDpiForWindow(owner);
    auto brush=CreateSolidBrush(surface);
    auto pen=CreatePen(PS_SOLID,MulDiv(focus?2:1,dpi,96),
        focus?(dark?RGB(88,166,255):RGB(9,105,218)):dark?RGB(65,75,88):RGB(190,201,213));
    auto oldPen=SelectObject(dc,pen),oldBrush=SelectObject(dc,brush);
    int diameter=MulDiv(10,dpi,96);
    RoundRect(dc,rect.left,rect.top,rect.right,rect.bottom,diameter,diameter);
    SelectObject(dc,oldBrush);SelectObject(dc,oldPen);
    DeleteObject(brush);DeleteObject(pen);
}
RECT dialogFieldRect(HWND owner,HWND field,DWORD_PTR padding) {
    RECT rect{};GetWindowRect(field,&rect);
    MapWindowPoints(nullptr,owner,reinterpret_cast<POINT*>(&rect),2);
    InflateRect(&rect,LOWORD(padding),HIWORD(padding));
    return rect;
}
LRESULT CALLBACK fieldFocus(HWND field,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR padding) {
    if(msg==WM_SHOWWINDOW || msg==WM_SETFOCUS || msg==WM_KILLFOCUS) {
        auto owner=GetParent(field);
        auto rect=dialogFieldRect(owner,field,padding);
        InflateRect(&rect,2,2);InvalidateRect(owner,&rect,TRUE);
    }
    return DefSubclassProc(field,msg,w,l);
}
void insetField(HWND owner,HWND field) {
    RECT rect{};GetWindowRect(field,&rect);
    MapWindowPoints(nullptr,owner,reinterpret_cast<POINT*>(&rect),2);
    auto dpi=GetDpiForWindow(owner);
    int dx=MulDiv(8,dpi,96);
    int dy=std::max(1,(int(rect.bottom-rect.top)-MulDiv(20,dpi,96))/2);
    InflateRect(&rect,-dx,-dy);
    SetWindowLongPtrW(field,GWL_STYLE,GetWindowLongPtrW(field,GWL_STYLE)&~WS_BORDER);
    SetWindowLongPtrW(field,GWL_EXSTYLE,GetWindowLongPtrW(field,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);
    SetWindowPos(field,nullptr,rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top,
        SWP_NOZORDER|SWP_FRAMECHANGED|SWP_NOACTIVATE);
    SendMessageW(field,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
    SetWindowSubclass(field,fieldFocus,1,MAKELONG(dx,dy));
}
LRESULT CALLBACK dialogFields(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT) {
        auto dc=HDC(w);
        RECT client{};GetClientRect(h,&client);FillRect(dc,&client,paper);
        for(auto item=GetWindow(h,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT)) {
            DWORD_PTR padding{};
            if(IsWindowVisible(item) && GetWindowSubclass(item,fieldFocus,1,&padding))
                inputFrame(h,dc,dialogFieldRect(h,item,padding),GetFocus()==item);
        }
        return TRUE;
    }
    if(msg==WM_LBUTTONDOWN) {
        for(auto item=GetWindow(h,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT)) {
            DWORD_PTR padding{};
            if(!IsWindowVisible(item) || !IsWindowEnabled(item) || !GetWindowSubclass(item,fieldFocus,1,&padding))continue;
            auto rect=dialogFieldRect(h,item,padding);
            if(PtInRect(&rect,POINT{short(LOWORD(l)),short(HIWORD(l))})){SetFocus(item);return 0;}
        }
    }
    return DefSubclassProc(h,msg,w,l);
}
