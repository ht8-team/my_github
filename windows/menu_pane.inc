// A real list box exposes the command labels to Windows and handles scrolling.
// The command model is shared with the system menu used in high contrast.
struct MenuPane {
    HWND list=nullptr;
    std::vector<MenuEntry> entries;
    EditSelection selection;
    int pressed=-1,wheel=0;
    bool scrolling=false;
    POINT pointer{};

    bool selectable(int n) const {
        return n>=0 && n<int(entries.size()) && entries[n].enabled;
    }
    int current() const {return int(SendMessageW(list,LB_GETCURSEL,0,0));}
    void select(int n) {
        if(!selectable(n))n=-1;
        if(current()!=n)SendMessageW(list,LB_SETCURSEL,n,0);
    }
    void step(int direction,bool edge=false) {
        int n=edge?-1:current(),count=int(entries.size());
        if(n<0)n=direction>0?-1:count;
        for(int i=0;i<count;++i) {
            n=(n+direction+count)%count;
            if(selectable(n)){select(n);return;}
        }
        select(-1);
    }
    void close(HWND h,bool restore=true) {
        int id=std::exchange(titleBar.openMenu,0);
        selection={};
        if(!id)return;
        if(GetCapture()==list)ReleaseCapture();
        if(restore)titleBar.exitMenu(h);
        else titleBar.beforeMenu=nullptr;
        ShowWindow(list,SW_HIDE);
        InvalidateRect(GetDlgItem(h,id),nullptr,FALSE);
        pressed=-1;
    }
    void invoke(HWND h,int n) {
        if(!selectable(n))return;
        int command=entries[n].command;
        auto opened=std::move(selection);
        close(h);
        if(localMode && !desktop.task.valid() && !cloning.job)menuCommand(h,command,&opened);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        if(d.itemID>=entries.size())return;
        const auto& entry=entries[d.itemID];
        RECT r=d.rcItem;
        auto dc=d.hDC;
        bool selected=entry.enabled && (d.itemState&ODS_SELECTED);
        if(d.itemID+1==entries.size()) {
            int bottom=r.bottom;
            r.bottom-=px(h,5);
            fill(dc,{r.left,r.bottom,r.right,bottom},border());
            fill(dc,{r.left+1,r.bottom,r.right-1,bottom-1},surface);
        }
        fill(dc,r,selected?blue:surface);
        fill(dc,{r.left,r.top,r.left+1,r.bottom},border());
        fill(dc,{r.right-1,r.top,r.right,r.bottom},border());
        if(!entry.command) {
            auto y=(r.top+r.bottom)/2;
            fill(dc,{r.left,y,r.right,y+1},border());
            return;
        }
        auto disabled=dark?RGB(103,116,132):RGB(153,162,174);
        auto fg=selected?white:entry.enabled?ink:disabled;
        int right=r.right-px(h,10);
        if(!entry.shortcut.empty()) {
            int width=labelWidth(dc,entry.shortcut,uiFonts(h).compactFont);
            label(dc,{right-width-2,r.top,right,r.bottom},entry.shortcut,uiFonts(h).compactFont,
                  selected?white:entry.enabled?muted:disabled,DT_RIGHT);
            right-=width+px(h,10);
        }
        label(dc,{r.left+px(h,20),r.top,right,r.bottom},entry.title,uiFonts(h).compactFont,fg);
    }
    void open(HWND h,int id,int direction) {
        if(!list) {
            list=CreateWindowExW(0,L"LISTBOX",nullptr,WS_CHILD|WS_VSCROLL|WS_CLIPSIBLINGS|
                LBS_NOINTEGRALHEIGHT|LBS_OWNERDRAWVARIABLE|LBS_HASSTRINGS,
                0,0,1,1,h,HMENU(INT_PTR(MENU_PANE)),app,nullptr);
            if(!list || !SetWindowSubclass(list,input,1,reinterpret_cast<DWORD_PTR>(this))) {
                if(list)DestroyWindow(list);
                list=nullptr;return;
            }
            scrollbars::attach(list);
        }
        auto u=[&](int x){return px(h,x);};
        // USER32 may cancel capture while resetting a list box. There is
        // no live menu during this transition, and focus must not go back
        // to the editor until the user actually dismisses the menu.
        int old=std::exchange(titleBar.openMenu,0);
        if(old) {
            if(GetCapture()==list)ReleaseCapture();
            ShowWindow(list,SW_HIDE);
            InvalidateRect(GetDlgItem(h,old),nullptr,FALSE);
        }
        pressed=-1;wheel=0;
        GetCursorPos(&pointer);
        SendMessageW(list,LB_RESETCONTENT,0,0);
        selection={};
        entries=menuEntries(h,id,&selection);
        auto dc=GetDC(list);
        int names=0,keys=0,height=0;
        for(int n=0;n<int(entries.size());++n) {
            const auto& entry=entries[n];
            names=std::max(names,labelWidth(dc,entry.title,uiFonts(h).compactFont));
            keys=std::max(keys,labelWidth(dc,entry.shortcut,uiFonts(h).compactFont));
            auto name=entry.title+(entry.shortcut.empty()?L"":L"\t"+entry.shortcut);
            if(entry.command && !entry.enabled)name+=L"（不可用）";
            int row=entry.command?u(30):2*u(5)+1;
            if(n+1==int(entries.size()))row+=u(5);
            SendMessageW(list,LB_ADDSTRING,0,LPARAM(name.c_str()));
            SendMessageW(list,LB_SETITEMHEIGHT,n,row);
            height+=row;
        }
        ReleaseDC(list,dc);
        RECT button{},client{};
        GetWindowRect(GetDlgItem(h,id),&button);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&button),2);
        GetClientRect(h,&client);
        int limit=std::max(u(30),int(client.bottom-button.bottom-u(6)));
        int width=std::max(u(160),names+keys+u(keys?48:32));
        bool overflow=height>limit;
        if(overflow)width+=GetSystemMetricsForDpi(SM_CXVSCROLL,GetDpiForWindow(h));
        width=std::min<int>(width,client.right);
        SetWindowPos(list,HWND_TOP,std::min<int>(button.left,client.right-width),button.bottom,
                     width,std::min(height,limit),SWP_NOACTIVATE);
        if(direction)step(direction,true);
        else select(-1);
        // A reused variable-height list can retain a scrollbar after the last
        // row shrinks, especially when reopening a menu at the same size.
        if(overflow!=bool(GetWindowLongPtrW(list,GWL_STYLE)&WS_VSCROLL))
            ShowScrollBar(list,SB_VERT,overflow);
        titleBar.openMenu=id;
        InvalidateRect(GetDlgItem(h,id),nullptr,FALSE);
        ShowWindow(list,SW_SHOWNA);
        SetFocus(list);
        SetCapture(list);
        RedrawWindow(list,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_FRAME);
    }
    void key(HWND h,WPARAM w,LPARAM l) {
        if(ShortcutGuide::pressed(w)) {
            if(!(l&(1L<<30))){close(h);PostMessageW(h,WM_COMMAND,SHORTCUT_GUIDE,0);}
            return;
        }
        if(auto command=WorkspaceZoom::shortcut(w)){close(h);PostMessageW(h,WM_COMMAND,command,0);return;}
        int id=titleBar.openMenu;
        switch(w) {
        case VK_UP:case VK_DOWN:step(w==VK_DOWN?1:-1);break;
        case VK_HOME:case VK_END:step(w==VK_HOME?1:-1,true);break;
        case VK_LEFT:case VK_RIGHT:
            id+=w==VK_RIGHT?1:-1;
            open(h,id<MENU_FILE?MENU_HELP:id>MENU_HELP?MENU_FILE:id,1);break;
        case VK_RETURN:case VK_SPACE:
            if(!(l&(1L<<30)))invoke(h,current());
            break;
        case VK_F11:
            if(FullScreen::shortcut(w) && !(l&(1L<<30))){close(h);PostMessageW(h,WM_COMMAND,VIEW_FULLSCREEN,0);}
            break;
        case VK_ESCAPE:case VK_MENU:case VK_F10:case VK_TAB:close(h);break;
        default:
            if(int next=TitleBar::access(w))open(h,next,1);
        }
    }
    void mouse(HWND h,UINT msg,LPARAM l) {
        POINT p{short(LOWORD(l)),short(HIWORD(l))};
        POINT screen=p;ClientToScreen(list,&screen);
        if(msg==WM_MOUSEMOVE && screen.x==pointer.x && screen.y==pointer.y)return;
        pointer=screen;
        RECT r{};GetClientRect(list,&r);
        if(!PtInRect(&r,p)) {
            for(int id=MENU_FILE;id<=MENU_HELP;++id) {
                RECT b{};GetWindowRect(GetDlgItem(h,id),&b);
                if(!PtInRect(&b,screen))continue;
                if(id!=titleBar.openMenu)open(h,id,0);
                else if(msg==WM_LBUTTONDOWN)close(h);
                return;
            }
            select(-1);pressed=-1;
            if(msg==WM_LBUTTONDOWN) {
                // Captured mouse messages use client coordinates even over
                // the non-client scrollbar. Let USER32 track the thumb.
                RECT box{};GetWindowRect(list,&box);
                if(PtInRect(&box,screen) && p.x>=r.right) {
                    scrolling=true;
                    ReleaseCapture();
                    SendMessageW(list,WM_NCLBUTTONDOWN,HTVSCROLL,MAKELPARAM(screen.x,screen.y));
                    scrolling=false;
                    if(titleBar.openMenu)SetCapture(list);
                } else close(h);
            }
            return;
        }
        int n=LOWORD(SendMessageW(list,LB_ITEMFROMPOINT,0,l));
        RECT row{};
        if(SendMessageW(list,LB_GETITEMRECT,n,LPARAM(&row))==LB_ERR)n=-1;
        if(n+1==int(entries.size()))row.bottom-=px(h,5);
        if(!PtInRect(&row,p))n=-1;
        select(n);
        if(msg==WM_LBUTTONDOWN)pressed=n;
        if(msg==WM_LBUTTONUP && std::exchange(pressed,-1)==n)invoke(h,n);
    }
    static LRESULT CALLBACK input(HWND list,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
        auto& pane=*reinterpret_cast<MenuPane*>(data);
        auto h=GetParent(list);
        if(msg==WM_NCDESTROY) {
            pane.list=nullptr;titleBar.openMenu=0;
            RemoveWindowSubclass(list,input,id);
        } else if(titleBar.openMenu)switch(msg) {
        case WM_GETDLGCODE:return DLGC_WANTALLKEYS;
        case WM_KEYDOWN:case WM_SYSKEYDOWN:
            if(msg==WM_SYSKEYDOWN && w==VK_F4){pane.close(h);return DefSubclassProc(list,msg,w,l);}
            pane.key(h,w,l);return 0;
        case WM_CHAR:case WM_SYSCHAR:return 0;
        case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:
            pane.mouse(h,msg,l);return 0;
        case WM_MOUSEWHEEL:
            pane.wheel+=GET_WHEEL_DELTA_WPARAM(w);
            while(std::abs(pane.wheel)>=WHEEL_DELTA) {
                bool down=pane.wheel<0;
                pane.wheel+=down?WHEEL_DELTA:-WHEEL_DELTA;
                pane.select(-1);
                for(int i=0;i<3;++i)SendMessageW(list,WM_VSCROLL,down?SB_LINEDOWN:SB_LINEUP,0);
            }
            return 0;
        case WM_RBUTTONDOWN:case WM_CANCELMODE:pane.close(h);return 0;
        case WM_CAPTURECHANGED:if(!pane.scrolling)pane.close(h);break;
        case WM_KILLFOCUS:pane.close(h,false);break;
        }
        return DefSubclassProc(list,msg,w,l);
    }
} menuPane;

void mainMenu(HWND h,int id,int direction) {
    if(desktop.task.valid())return;
    fullScreen.reveal(h,true);
    if(titleBar.enabled) {
        if(!TitleBar::menuFocused(h) && !titleBar.openMenu)SetFocus(GetDlgItem(h,id));
        menuPane.open(h,id,direction);
        if(titleBar.openMenu)return;
    }
    auto menu=CreatePopupMenu();
    EditSelection opened;
    for(const auto& entry:menuEntries(h,id,&opened)) {
        if(!entry.command){AppendMenuW(menu,MF_SEPARATOR,0,nullptr);continue;}
        auto name=menuText(entry.title)+(entry.shortcut.empty()?L"":L"\t"+entry.shortcut);
        AppendMenuW(menu,MF_STRING|(entry.enabled?MF_ENABLED:MF_GRAYED),entry.command,name.c_str());
    }
    int choice=popup(h,id,menu);
    titleBar.exitMenu(h);
    if(choice)menuCommand(h,choice,&opened);
}
