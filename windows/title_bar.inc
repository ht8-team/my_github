// Keep WS_OVERLAPPEDWINDOW so Windows owns move, resize, the system menu,
// taskbar commands and restore bounds. Only reclaim the caption at the top.
struct TitleBar {
    bool enabled=false,active=true;
    HWND priorFocus=nullptr;
    static bool control(int id){return id>=FRAME_MINIMIZE && id<=FRAME_CLOSE;}
    static bool menu(int id){return id>=MENU_FILE && id<=MENU_HELP;}
    int controlsWidth(HWND h) const {return enabled?3*px(h,45):0;}
    static POINT point(HWND h,LPARAM l) {
        POINT p{short(LOWORD(l)),short(HIWORD(l))};
        ScreenToClient(h,&p);return p;
    }
    static bool topGrip(HWND h,POINT p) {
        return !IsZoomed(h) && p.y>=0 && p.y<px(h,3);
    }
    void layout(HWND h) const {
        if(!enabled)return;
        RECT r{};GetClientRect(h,&r);
        int width=px(h,45),height=px(h,28);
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
