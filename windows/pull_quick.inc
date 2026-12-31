// Non-activating companion window. Keep the original list and search focus
// while the cursor crosses the gap or the reader is scrolled with the wheel.
struct PullQuick {
    HWND window=nullptr,owner=nullptr;
    int index=-1;
    Json pr=Json::object(),checks=Json::object();
    int titleHeight=44;
    bool keyboard=false;
    RECT web{};
    void hide() {
        if(owner)KillTimer(owner,4);
        if(window)ShowWindow(window,SW_HIDE);
        index=-1;keyboard=false;
    }
    void close() {
        hide();
        if(window)DestroyWindow(window);
        window=owner=nullptr;
    }
    void update(const Json& result) {
        checks=result;
        if(index>=0 && window)InvalidateRect(window,nullptr,TRUE);
    }
    static LRESULT CALLBACK previewText(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
        // The Rich Edit normally focuses itself on click and closes the picker.
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK || msg==WM_RBUTTONDOWN || msg==WM_CONTEXTMENU)return 0;
        return DefSubclassProc(item,msg,w,l);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<PullQuick*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            SetWindowLongPtrW(h,DWLP_USER,l);
            SetWindowSubclass(GetDlgItem(h,DETAIL),previewText,1,0);
            send(h,DETAIL,EM_SETBKGNDCOLOR,0,surface);
            return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT){self->paint(h,HDC(w));return TRUE;}
        if(msg==WM_MOUSEACTIVATE){SetWindowLongPtrW(h,DWLP_MSGRESULT,MA_NOACTIVATE);return TRUE;}
        if(msg==WM_SETCURSOR && LOWORD(l)==HTCLIENT) {
            POINT at{};GetCursorPos(&at);ScreenToClient(h,&at);
            SetCursor(LoadCursorW(nullptr,PtInRect(&self->web,at)?IDC_HAND:IDC_ARROW));return TRUE;
        }
        if(msg==WM_LBUTTONUP && PtInRect(&self->web,POINT{short(LOWORD(l)),short(HIWORD(l))})) {
            SendMessageW(self->owner,WM_APP+72,self->index,0);return TRUE;
        }
        if(msg==WM_MOUSEWHEEL){send(h,DETAIL,WM_VSCROLL,GET_WHEEL_DELTA_WPARAM(w)>0?SB_LINEUP:SB_LINEDOWN);return TRUE;}
        return FALSE;
    }
    void paint(HWND h,HDC dc) {
        RECT r{};GetClientRect(h,&r);fill(dc,r,surface);
        auto u=[&](int n){return px(h,n);};
        int pad=u(16),right=r.right-pad;
        fill(dc,{0,0,r.right,u(43)},canvas);
        fill(dc,{0,u(43),r.right,u(43)+1},border());
        web={right-u(103),u(6),right,u(37)};
        label(dc,web,L"在 GitHub 查看 ↗",compactFont,accent,DT_RIGHT);
        label(dc,{pad,0,web.left-u(4),u(43)},L"#"+wide(pr.value("number",""))+L"   "+wide(pr.value("author","")),compactBold,ink);
        bool draft=pr.value("draft",false);
        auto background=draft?RGB(87,96,106):RGB(26,127,55);
        auto pen=SelectObject(dc,GetStockObject(NULL_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc,background);
        RoundRect(dc,pad,u(56),pad+u(78),u(80),u(24),u(24));
        SelectObject(dc,brush);SelectObject(dc,pen);
        glyph(dc,draft?draftPullGlyph:PICKER_PULLS,pad+u(8),u(60),u(16),white);
        label(dc,{pad+u(28),u(56),pad+u(75),u(80)},draft?L"草稿":L"开放中",compactFont,white);
        auto state=checks.value("state","");
        checkIcon(dc,pad+u(94),u(60),u(16),state);
        label(dc,{pad+u(116),u(56),right,u(80)},checkSummary(checks),compactFont,muted);
        auto title=wide(pr.value("title",""));
        auto font=SelectObject(dc,heading);SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);
        RECT area{pad,u(90),right,u(90)+titleHeight};
        DrawTextW(dc,title.c_str(),-1,&area,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS|DT_EDITCONTROL);
        SelectObject(dc,font);
        label(dc,{pad,area.bottom+u(2),right,area.bottom+u(25)},wide(pr.value("head",""))+L"  →  "+wide(pr.value("base","")),compactFont,accent);
        int divider=area.bottom+u(33);
        fill(dc,{pad,divider,right,divider+1},border());
        int y=r.bottom-u(34);
        fill(dc,{0,y,r.right,y+1},border());
        label(dc,{pad,y,right-u(118),r.bottom},wide(pr.value("sha","").substr(0,8))+L"   ·   "+wide(pr.value("date","")),smallFont,muted);
        label(dc,{pad,y,right,r.bottom},keyboard?L"Enter 查看详情":L"单击列表项查看详情",smallFont,muted,DT_RIGHT);
    }
    void show(HWND h,int row,int source,const Json& data,const Json& result,bool keys,int header) {
        RECT at{},picker{},list{};
        auto item=GetDlgItem(h,PICKER_LIST);
        if(row<0 || send(h,PICKER_LIST,LB_GETITEMRECT,row,(LPARAM)&at)==LB_ERR)return;
        GetClientRect(item,&list);
        if(keys && (at.bottom<=0 || at.top+header>=list.bottom)) {
            send(h,PICKER_LIST,LB_SETTOPINDEX,row);
            if(send(h,PICKER_LIST,LB_GETITEMRECT,row,(LPARAM)&at)==LB_ERR)return;
        }
        at.top+=header;
        if(at.bottom<=0 || at.top>=list.bottom)return;
        GetWindowRect(h,&picker);MapWindowPoints(item,nullptr,reinterpret_cast<POINT*>(&at),2);
        auto u=[&](int n){return px(h,n);};
        MONITORINFO monitor{sizeof monitor};
        if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor))return;
        auto work=monitor.rcWork;
        int width=std::min<int>(u(408),work.right-work.left),height=std::min<int>(u(402),work.bottom-work.top);
        int gap=u(8),x=picker.right+gap;
        if(x+width>work.right)x=picker.left-gap-width;
        if(x<work.left) {
            int left=picker.left-work.left-gap,right=work.right-picker.right-gap;
            width=std::max(left,right);
            if(width<u(265))return;
            x=right>=left?picker.right+gap:work.left;
        }
        if(height<u(275))return;
        int y=at.top+height<=work.bottom?at.top:at.bottom-height;
        y=std::clamp<int>(y,work.top,work.bottom-height);
        owner=h;
        if(!window)window=CreateDialogParamW(app,MAKEINTRESOURCEW(PULL_QUICK),h,proc,(LPARAM)this);
        if(!window)return;
        KillTimer(h,4);index=source;pr=data;checks=result;keyboard=keys;
        SetWindowPos(window,HWND_TOP,x,y,width,height,SWP_NOACTIVATE);
        RECT body{};GetClientRect(window,&body);
        HDC dc=GetDC(window);
        titleHeight=labelWidth(dc,wide(pr.value("title","")),heading)<=body.right-u(32)?u(24):u(48);
        ReleaseDC(window,dc);
        int top=u(133)+titleHeight;
        MoveWindow(GetDlgItem(window,DETAIL),u(16),top,body.right-u(31),body.bottom-u(43)-top,TRUE);
        auto text=pr.value("body","");
        if(text.empty())text="此拉取请求没有填写说明。";
        Reader view;view.compact=true;view.open(window,{{"text",text},{"runs",mygh::markdown(text)}});
        SetWindowTextW(window,(L"拉取请求  #"+wide(pr.value("number",""))+L"  "+wide(pr.value("title",""))).c_str());
        ShowWindow(window,SW_SHOWNOACTIVATE);InvalidateRect(window,nullptr,TRUE);
    }
    void leave() {
        if(index>=0 && !keyboard)SetTimer(owner,4,500,nullptr);
    }
    void expire() {
        if(keyboard)return;
        POINT cursor{};GetCursorPos(&cursor);RECT bounds{};
        if(window && GetWindowRect(window,&bounds) && PtInRect(&bounds,cursor))return;
        hide();
    }
};
