// Keep WS_OVERLAPPEDWINDOW so Windows owns move, resize, the system menu,
// taskbar commands and restore bounds. Only reclaim the caption at the top.
struct TitleBar {
    bool enabled=false,active=true;
    int openMenu=0;
    bool visible() const {
        return fullScreen.active?fullScreen.revealed:enabled || (localMode && !cloning.job);
    }
    HWND priorFocus=nullptr;
    HWND beforeMenu=nullptr;
    static bool control(int id){return id>=FRAME_MINIMIZE && id<=FRAME_CLOSE;}
    static bool menu(int id){return id>=MENU_FILE && id<=MENU_HELP;}
    static constexpr std::wstring_view accessKeys=L"FEVRBH";
    static int access(WPARAM key) {
        if(key>127)return 0;
        auto i=accessKeys.find(wchar_t(std::towupper(wchar_t(key))));
        return i==accessKeys.npos?0:MENU_FILE+int(i);
    }
    static bool menuFocused(HWND h) {
        auto focus=GetFocus();
        return focus && GetParent(focus)==h && menu(GetDlgCtrlID(focus));
    }
    void exitMenu(HWND h) {
        auto target=std::exchange(beforeMenu,nullptr);
        if(!menuFocused(h) && GetFocus()!=GetDlgItem(h,MENU_PANE))return;
        if(!target || !IsChild(h,target) || !IsWindowVisible(target) || !IsWindowEnabled(target))
            target=GetDlgItem(h,LOCAL_CHANGES);
        SetFocus(target);
    }
    bool activate(HWND h,WPARAM key) {
        if(!localMode || cloning.job || GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_SHIFT)<0)return false;
        if(key && !access(key))return false;
        fullScreen.reveal(h,true);
        if(!key) {
            if(menuFocused(h))exitMenu(h);
            else SetFocus(GetDlgItem(h,MENU_FILE));
            return true;
        }
        int id=access(key);
        if(!id)return false;
        SetFocus(GetDlgItem(h,id));
        PostMessageW(h,WM_COMMAND,id,0);
        return true;
    }
    bool input(HWND h,int id,UINT msg,WPARAM w,LPARAM l) {
        if(!localMode || cloning.job)return false;
        if(menu(id) && (msg==WM_SETFOCUS || msg==WM_KILLFOCUS)) {
            auto previous=HWND(w);
            if(msg==WM_SETFOCUS && previous && GetParent(previous)==h && !menu(GetDlgCtrlID(previous)))
                beforeMenu=previous;
            for(int i=MENU_FILE;i<=MENU_HELP;++i)InvalidateRect(GetDlgItem(h,i),nullptr,FALSE);
        }
        if(msg!=WM_SYSCHAR && msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN && msg!=WM_SYSKEYDOWN)return false;
        if(GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_SHIFT)<0)return false;
        if(msg==WM_SYSCHAR && access(w))return (l&(1L<<30)) || activate(h,w);
        if(msg==WM_SYSCHAR)return false;
        if(w==VK_F10 && GetKeyState(VK_MENU)>=0)
            return msg==WM_GETDLGCODE || (l&(1L<<30)) || activate(h,0);
        if(!menu(id) || GetKeyState(VK_MENU)<0)return false;
        bool letter=w>='A' && w<='Z' && access(w);
        if(w!=VK_LEFT && w!=VK_RIGHT && w!=VK_DOWN && w!=VK_UP && w!=VK_ESCAPE && w!=VK_RETURN && !letter)
            return false;
        if(msg==WM_GETDLGCODE)return true;
        if(w==VK_ESCAPE)exitMenu(h);
        else if(w==VK_LEFT || w==VK_RIGHT) {
            int next=id+(w==VK_RIGHT?1:-1);
            SetFocus(GetDlgItem(h,next>MENU_HELP?MENU_FILE:next<MENU_FILE?MENU_HELP:next));
        } else if(!(l&(1L<<30))) {
            if(letter)activate(h,w);
            else PostMessageW(h,WM_COMMAND,MAKEWPARAM(id,w==VK_UP),0);
        }
        return true;
    }
    int controlsWidth(HWND h) const {return fullScreen.active?px(h,124):enabled?3*px(h,45):0;}
    static POINT point(HWND h,LPARAM l) {
        POINT p{short(LOWORD(l)),short(HIWORD(l))};
        ScreenToClient(h,&p);return p;
    }
    static bool topGrip(HWND h,POINT p) {
        return !fullScreen.active && !IsZoomed(h) && p.y>=0 && p.y<px(h,3);
    }
    void layout(HWND h) const {
        RECT r{};GetClientRect(h,&r);
        int width=px(h,45),height=px(h,28);
        if(fullScreen.active && fullScreen.revealed)
            SetWindowPos(GetDlgItem(h,VIEW_FULLSCREEN),HWND_TOP,r.right-controlsWidth(h),0,controlsWidth(h),height,
                         SWP_NOACTIVATE|SWP_SHOWWINDOW);
        else ShowWindow(GetDlgItem(h,VIEW_FULLSCREEN),SW_HIDE);
        if(fullScreen.active) {
            for(int id:{FRAME_MINIMIZE,FRAME_MAXIMIZE,FRAME_CLOSE})ShowWindow(GetDlgItem(h,id),SW_HIDE);
            return;
        }
        if(!enabled)return;
        auto caption=IsZoomed(h)?L"还原":L"最大化";
        if(text(h,FRAME_MAXIMIZE)!=caption)set(h,FRAME_MAXIMIZE,caption);
        for(int id:{FRAME_MINIMIZE,FRAME_MAXIMIZE,FRAME_CLOSE}) {
            auto item=GetDlgItem(h,id);
            SetWindowPos(item,nullptr,r.right-width*(FRAME_CLOSE+1-id),0,width,height,
                         SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
            InvalidateRect(item,nullptr,FALSE);
        }
    }
    void updateActive(HWND h,bool state) {
        if(active==state)return;
        active=state;
        RECT r{};GetClientRect(h,&r);r.bottom=px(h,28);
        RedrawWindow(h,&r,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
    void invoke(HWND h,int id) {
        auto previous=std::exchange(priorFocus,nullptr);
        if(GetFocus()==GetDlgItem(h,id) && previous && IsChild(h,previous) &&
           IsWindowEnabled(previous) && IsWindowVisible(previous))SetFocus(previous);
        auto action=id==FRAME_CLOSE?SC_CLOSE:id==FRAME_MINIMIZE?SC_MINIMIZE:
                    IsZoomed(h)?SC_RESTORE:SC_MAXIMIZE;
        SendMessageW(h,WM_SYSCOMMAND,action,0);
    }
    static LRESULT CALLBACK frame(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
        auto& self=*reinterpret_cast<TitleBar*>(data);
        if(fullScreen.active && !IsIconic(h)) {
            if(msg==WM_NCCALCSIZE)return 0;
            if(msg==WM_NCHITTEST)return HTCLIENT;
        }
        if(msg==WM_NCCALCSIZE && !IsIconic(h)) {
            // RECT is the first member of NCCALCSIZE_PARAMS for wParam=TRUE.
            auto& area=*reinterpret_cast<RECT*>(l);
            LONG top=area.top;
            DefSubclassProc(h,msg,w,l);
            if(IsZoomed(h)) {
                auto dpi=GetDpiForWindow(h);
                top+=GetSystemMetricsForDpi(SM_CYFRAME,dpi)+GetSystemMetricsForDpi(SM_CXPADDEDBORDER,dpi);
            }
            area.top=top;
            return 0;
        }
        if(msg==WM_NCHITTEST && !IsIconic(h)) {
            auto p=point(h,l);
            RECT r{};GetClientRect(h,&r);
            if(PtInRect(&r,p)) {
                if(topGrip(h,p)) {
                    if(p.x<px(h,7))return HTTOPLEFT;
                    if(p.x>=r.right-px(h,7))return HTTOPRIGHT;
                    return HTTOP;
                }
                if(p.y>=px(h,28))return HTCLIENT;
                auto child=ChildWindowFromPointEx(h,p,CWP_SKIPINVISIBLE);
                if(child && child!=h)return HTCLIENT;
                if(p.x<px(h,33) && (!welcome() || cloning.job))return HTSYSMENU;
                return HTCAPTION;
            }
        }
        if(msg==WM_NCACTIVATE) {
            self.updateActive(h,w!=FALSE);
            return DefSubclassProc(h,msg,w,-1);
        }
        if(msg==WM_NCDESTROY) {
            RemoveWindowSubclass(h,frame,id);
            self.enabled=false;self.priorFocus=nullptr;
        }
        return DefSubclassProc(h,msg,w,l);
    }
    void install(HWND h) {
        HIGHCONTRASTW contrast{sizeof(contrast)};
        if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0) &&
           (contrast.dwFlags&HCF_HIGHCONTRASTON))return;
        if(!SetWindowSubclass(h,frame,1,reinterpret_cast<DWORD_PTR>(this)))return;
        enabled=true;
        SetWindowPos(h,nullptr,0,0,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE|SWP_FRAMECHANGED);
    }
    void draw(HWND h,HDC dc,RECT r) const;
    void button(HWND h,const DRAWITEMSTRUCT& item,bool hot,bool pressed) const;
} titleBar;
