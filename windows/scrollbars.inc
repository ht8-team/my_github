// Repaint only the native non-client tracks. USER32 retains the scroll range,
// hit targets, arrow repeat, capture, keyboard navigation and accessibility.
COLORREF border();
namespace scrollbars {
bool highContrast() {
    HIGHCONTRASTW settings{sizeof settings};
    return !SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof settings,&settings,0) ||
        (settings.dwFlags&HCF_HIGHCONTRASTON);
}
bool useSystem=highContrast();

struct Track {
    RECT bounds{};
    int first=0,last=0,button=0;
    bool pressed=false;
};
bool locate(HWND item,const RECT& window,const RECT& client,bool vertical,Track& track) {
    SCROLLBARINFO info{sizeof info};
    if(!GetScrollBarInfo(item,vertical?OBJID_VSCROLL:OBJID_HSCROLL,&info) ||
       (info.rgstate[0]&STATE_SYSTEM_INVISIBLE))return false;
    auto r=info.rcScrollBar;
    // Never draw over text, a selection, or an adjacent window when a control
    // is being resized or has supplied non-standard scrollbar geometry.
    RECT overlap{};
    if(IsRectEmpty(&r) || r.left<window.left || r.top<window.top || r.right>window.right ||
       r.bottom>window.bottom || IntersectRect(&overlap,&r,&client))return false;
    OffsetRect(&r,-window.left,-window.top);
    track={r,info.xyThumbTop,info.xyThumbBottom,info.dxyLineButton,
        (info.rgstate[3]&STATE_SYSTEM_PRESSED)!=0};
    return true;
}
COLORREF shade(int amount) {
    return mygh::appearance::blend(surface,dark?0xffffff:0,amount);
}
void paintTrack(HWND item,HDC dc,const Track& track,bool vertical,bool hover) {
    const auto& r=track.bounds;
    int width=vertical?r.right-r.left:r.bottom-r.top;
    int length=vertical?r.bottom-r.top:r.right-r.left;
    int center=width/2;
    auto point=[&](int across,int along) -> POINT {
        return {r.left+(vertical?across:along),r.top+(vertical?along:across)};
    };
    bool hot=hover || track.pressed;
    SetDCBrushColor(dc,surface);
    FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    if(vertical && (GetDlgCtrlID(item)==HINT_LIST || GetDlgCtrlID(item)==MENU_PANE)) {
        // These lists draw their border in the client area. Continue the
        // bottom and right edges around the non-client part of the popup.
        SetDCBrushColor(dc,border());
        RECT edge{r.right-1,r.top,r.right,r.bottom},base{r.left,r.bottom-1,r.right,r.bottom};
        FillRect(dc,&edge,(HBRUSH)GetStockObject(DC_BRUSH));
        FillRect(dc,&base,(HBRUSH)GetStockObject(DC_BRUSH));
    }
    int size=std::min<int>(width-2,px(item,hot?8:4));
    if(size>0 && track.first>=0 && track.last>track.first && track.last<=length) {
        // RoundRect with a null pen shrinks even the middle of a short
        // thumb. Fill the body and sample the caps at pixel centers instead.
        SetDCBrushColor(dc,shade(hot?50:20));
        auto strip=[&](int begin,int end,int inset) {
            auto a=point(center-size/2+inset,begin);
            auto b=point(center-size/2+size-inset,end);
            RECT box{a.x,a.y,b.x,b.y};
            FillRect(dc,&box,(HBRUSH)GetStockObject(DC_BRUSH));
        };
        int radius=std::min(size,track.last-track.first)/2;
        strip(track.first+radius,track.last-radius,0);
        for(int i=0;i<radius;++i) {
            int y=2*(radius-i)-1,x=2*radius-1;
            while(x*x+y*y>4*radius*radius)x-=2;
            int inset=radius-(x+1)/2;
            strip(track.first+i,track.first+i+1,inset);
            strip(track.last-i-1,track.last-i,inset);
        }
    }
    // The line buttons remain functional at both ends. Reveal their glyphs
    // when the pointer enters the track without changing the thumb's range.
    if(hot && track.button>0 && track.button*2<=length) {
        int span=std::min({px(item,3),(width-1)/2,track.button/3});
        SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,shade(50));
        for(int sign:{-1,1}) {
            int mid=sign<0?track.button/2:length-track.button/2;
            POINT pts[]={point(center-span,mid-sign*span/2),point(center,mid+sign*(span+1)/2),
                         point(center+span,mid-sign*span/2)};
            Polyline(dc,pts,3);
        }
    }
}

void paint(HWND item,HDC output,DWORD_PTR hot) {
    if(useSystem || !IsWindowVisible(item))return;
    auto style=GetWindowLongPtrW(item,GWL_STYLE);
    if(!(style&(WS_VSCROLL|WS_HSCROLL)))return;
    RECT window{},client{};
    if(!GetWindowRect(item,&window) || !GetClientRect(item,&client))return;
    MapWindowPoints(item,nullptr,reinterpret_cast<POINT*>(&client),2);
    Track v,h;
    bool vertical=(style&WS_VSCROLL) && locate(item,window,client,true,v);
    bool horizontal=(style&WS_HSCROLL) && locate(item,window,client,false,h);
    if(!vertical && !horizontal)return;
    auto dc=output?output:GetWindowDC(item);
    if(!dc)return;
    if(int saved=SaveDC(dc)) {
        if(vertical)paintTrack(item,dc,v,true,hot==HTVSCROLL);
        if(horizontal)paintTrack(item,dc,h,false,hot==HTHSCROLL);
        if(vertical && horizontal) {
            RECT corner{v.bounds.left,h.bounds.top,v.bounds.right,h.bounds.bottom};
            SetDCBrushColor(dc,surface);
            FillRect(dc,&corner,(HBRUSH)GetStockObject(DC_BRUSH));
        }
        RestoreDC(dc,saved);
    }
    if(!output)ReleaseDC(item,dc);
}

LRESULT CALLBACK frames(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR hot) {
    if(msg==WM_NCDESTROY) {
        RemoveWindowSubclass(item,frames,id);
        return DefSubclassProc(item,msg,w,l);
    }
    bool refresh=false;
    switch(msg) {
    case WM_NCMOUSEMOVE:
        if(w==HTVSCROLL || w==HTHSCROLL) {
            if(!hot) {
                TRACKMOUSEEVENT track{sizeof track,TME_NONCLIENT|TME_LEAVE,item};
                TrackMouseEvent(&track);
            }
            hot=w;
        } else hot=0;
        SetWindowSubclass(item,frames,id,hot);refresh=true;break;
    case WM_NCMOUSELEAVE:case WM_CANCELMODE:case WM_SHOWWINDOW:
        if(hot)SetWindowSubclass(item,frames,id,0);
        hot=0;refresh=msg!=WM_SHOWWINDOW || w;break;
    case WM_PRINT:refresh=(l&PRF_NONCLIENT)!=0;break;
    case WM_PAINT:refresh=!w;break;
    case WM_NCPAINT:case WM_SIZE:case WM_NCLBUTTONDOWN:case WM_NCLBUTTONDBLCLK:
    case WM_VSCROLL:case WM_HSCROLL:case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:
    case WM_KEYDOWN:case WM_KEYUP:case WM_CHAR:case WM_LBUTTONUP:case WM_CAPTURECHANGED:
    case LB_SETTOPINDEX:case LB_SETCURSEL:case LB_SETCARETINDEX:case LB_SETHORIZONTALEXTENT:
    case EM_LINESCROLL:case EM_SCROLLCARET:case EM_SCROLL:case EM_SETSEL:
        refresh=true;break;
    }
    auto result=DefSubclassProc(item,msg,w,l);
    // A native scroll loop can dispatch more messages, including destruction.
    if(refresh && GetWindowSubclass(item,frames,id,&hot))
        paint(item,msg==WM_PRINT?HDC(w):nullptr,hot);
    return result;
}
void attach(HWND item) {
    wchar_t name[32]{};
    GetClassNameW(item,name,32);
    if(!_wcsicmp(name,L"ListBox") || !_wcsicmp(name,L"RichEdit50W") ||
       (!_wcsicmp(name,L"Edit") && (GetWindowLongPtrW(item,GWL_STYLE)&ES_MULTILINE)))
        SetWindowSubclass(item,frames,1,0);
}
void settingsChanged() {
    bool next=highContrast();
    if(std::exchange(useSystem,next)==next)return;
    EnumThreadWindows(GetCurrentThreadId(),[](HWND h,LPARAM) -> BOOL {
        RedrawWindow(h,nullptr,nullptr,RDW_FRAME|RDW_INVALIDATE|RDW_ALLCHILDREN);
        return TRUE;
    },0);
}
}
