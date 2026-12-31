// Native edit controls keep focus, keyboard navigation, accessibility and IME.
// Windows can omit cue text for disabled fields. Draw it in the secondary
// color there and in dark dialogs, without ever covering actual text.
LRESULT CALLBACK darkCue(HWND field,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    auto result=DefSubclassProc(field,msg,w,l);
    if((msg!=WM_PAINT && msg!=WM_PRINTCLIENT) || (!dark && IsWindowEnabled(field)) || GetWindowTextLengthW(field))return result;
    wchar_t cue[128]{};
    if(!SendMessageW(field,EM_GETCUEBANNER,(WPARAM)cue,128) || !cue[0])return result;
    auto dc=msg==WM_PAINT?GetDC(field):(HDC)w;
    if(!dc)return result;
    auto saved=SaveDC(dc);
    RECT r{};GetClientRect(field,&r);FillRect(dc,&r,paper);
    r.left+=px(field,2);
    SelectObject(dc,(HFONT)SendMessageW(field,WM_GETFONT,0,0));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,muted);
    DrawTextW(dc,cue,-1,&r,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    RestoreDC(dc,saved);
    if(msg==WM_PAINT)ReleaseDC(field,dc);
    return result;
}
void inputFrame(HWND owner,HDC dc,RECT rect,bool focus) {
    auto brush=CreateSolidBrush(surface);
    auto pen=CreatePen(PS_SOLID,px(owner,focus?2:1),
        focus?(dark?accent:blue):dark?RGB(65,75,88):RGB(190,201,213));
    auto oldPen=SelectObject(dc,pen),oldBrush=SelectObject(dc,brush);
    int diameter=px(owner,10);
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
    if(GetWindowLongPtrW(field,GWL_STYLE)&ES_MULTILINE)dy=std::min(dx,dy);
    InflateRect(&rect,-dx,-dy);
    SetWindowLongPtrW(field,GWL_STYLE,GetWindowLongPtrW(field,GWL_STYLE)&~WS_BORDER);
    SetWindowLongPtrW(field,GWL_EXSTYLE,GetWindowLongPtrW(field,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);
    SetWindowPos(field,nullptr,rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top,
        SWP_NOZORDER|SWP_FRAMECHANGED|SWP_NOACTIVATE);
    SendMessageW(field,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
    SetWindowSubclass(field,fieldFocus,1,MAKELONG(dx,dy));
    SetWindowSubclass(field,darkCue,1,0);
}
LRESULT CALLBACK dialogFields(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT) {
        auto dc=HDC(w);
        RECT client{};GetClientRect(h,&client);FillRect(dc,&client,paper);
        if(GetDlgItem(h,PROFILE_HEADING) || GetDlgItem(h,MANAGED_SOURCE) || GetDlgItem(h,DICTIONARY_COUNT) || GetDlgItem(h,HANDOFF_LINK) || GetDlgItem(h,RANGE_COUNT) || GetDlgItem(h,FILE_JUMP_COUNT) || GetDlgItem(h,OPT_NAV) || GetDlgItem(h,CREDIT_COUNT) || GetDlgItem(h,PEOPLE_IDENTITY) || GetDlgItem(h,REPO_ACCOUNT_ROUTE))for(int id:{ITEMS,OPT_EMPTY,CREDIT_LIST,CREDIT_EMPTY}) {
            auto list=GetDlgItem(h,id);
            if(IsWindowVisible(list)) {
                int gap=MulDiv(2,GetDpiForWindow(h),96);
                inputFrame(h,dc,dialogFieldRect(h,list,MAKELONG(gap,gap)),GetFocus()==list);
            }
        }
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
