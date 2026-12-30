// The pending view owns pixels only. Old line keys, search hits and copy
// targets are removed before the worker can deliver another file.
struct DiffTransition {
    struct Frame {
        HDC dc=nullptr;
        HBITMAP bitmap=nullptr;
        HGDIOBJ previous=nullptr;
        RECT bounds{};
        bool night=dark;
        Frame()=default;
        Frame(const Frame&)=delete;
        Frame& operator=(const Frame&)=delete;
        ~Frame() {
            if(previous)SelectObject(dc,previous);
            if(dc)DeleteDC(dc);
            if(bitmap)DeleteObject(bitmap);
        }
    };
    std::unique_ptr<Frame> frame;
    ULONGLONG deadline=0;
    bool slow=false;
    void finish(HWND h) {
        if(!deadline)return;
        deadline=0;slow=false;frame.reset();
        InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,TRUE);
    }
    void tick(HWND h,ULONGLONG now=GetTickCount64()) {
        if(!deadline || slow || now<deadline)return;
        frame.reset();slow=true;
        InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
    }
    void paint(HWND item,HDC dc) const {
        RECT r{};GetClientRect(item,&r);
        auto h=GetParent(item);
        // Resetting a native list may remove its scrollbars.
        if(frame && frame->night==dark &&
           std::abs(r.right-frame->bounds.right)<=px(h,24) && std::abs(r.bottom-frame->bounds.bottom)<=px(h,24)) {
            if(!EqualRect(&r,&frame->bounds))fill(dc,r,surface);
            if(BitBlt(dc,0,0,std::min(r.right,frame->bounds.right),std::min(r.bottom,frame->bounds.bottom),
                      frame->dc,0,0,SRCCOPY))return;
        }
        fill(dc,r,surface);
        if(!slow)return;
        auto u=[&](int n){return px(h,n);};
        int x=r.right/2,y=r.bottom/2;
        if(r.bottom>=u(84)) {
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::Pen ring(rgb(border()),float(u(3))),arc(rgb(accent),float(u(3)));
            g.DrawEllipse(&ring,x-u(11),y-u(27),u(22),u(22));
            g.DrawArc(&arc,x-u(11),y-u(27),u(22),u(22),-90.0f,235.0f);
            y+=u(15);
        }
        label(dc,{0,y-u(14),r.right,y+u(14)},L"正在读取文件差异…",uiFonts(h).bodyFont,muted,DT_CENTER);
    }
    bool handle(HWND item,UINT msg,WPARAM w) {
        if(!deadline)return false;
        if(msg==WM_NCDESTROY || (msg==WM_SHOWWINDOW && !w)) {
            frame.reset();
            if(msg==WM_NCDESTROY){deadline=0;slow=false;}
            return false;
        }
        if(msg==WM_ERASEBKGND)return true;
        if(msg==WM_PRINTCLIENT){paint(item,HDC(w));return true;}
        if(msg==WM_PAINT) {
            if(w){paint(item,HDC(w));return true;}
            PAINTSTRUCT ps{};
            auto dc=BeginPaint(item,&ps);
            paint(item,dc);EndPaint(item,&ps);return true;
        }
        return msg==WM_CONTEXTMENU || msg==WM_COPY || msg==WM_LBUTTONDOWN ||
            msg==WM_LBUTTONDBLCLK || msg==WM_RBUTTONDOWN || msg==WM_RBUTTONUP ||
            (msg==WM_KEYDOWN && (w==VK_SPACE || w==VK_DELETE || w==VK_RETURN));
    }
};
