// Keep logical widths separate from the widths that currently fit on screen.
// Only explicit user adjustments change a preference.
enum class Pane { sidebar,history,stash };
struct PaneWidths {
    static constexpr int standard=250;
    int lastControl=0;
    int side=standard,history=standard,stash=standard;
    int& value(Pane pane) {
        return pane==Pane::sidebar?side:pane==Pane::history?history:stash;
    }
    static const wchar_t* name(Pane pane) {
        return pane==Pane::sidebar?L"Sidebar":pane==Pane::history?L"HistoryFiles":L"StashedFiles";
    }
    static int minimum(Pane pane){return pane==Pane::sidebar?220:145;}
    // Leave room for both fixed gutters and a full search hit in split mode.
    static int reserve(Pane pane){return pane==Pane::sidebar?518:376;}
    static constexpr int limit=16384;
#ifdef MYGH_SCREEN_FIXTURE
    std::wstring key;
#else
    std::wstring key=L"Software\\MyGitHub\\Layout";
#endif
    void load() {
        for(auto pane:{Pane::sidebar,Pane::history,Pane::stash}) {
            DWORD width=0,bytes=sizeof(width);
            value(pane)=!key.empty() && RegGetValueW(HKEY_CURRENT_USER,key.c_str(),name(pane),
                RRF_RT_REG_DWORD,nullptr,&width,&bytes)==ERROR_SUCCESS &&
                width>=DWORD(minimum(pane)) && width<=limit?int(width):standard;
        }
    }
    void save(Pane pane) {
        if(key.empty())return;
        DWORD width=value(pane);
        if(width==standard)RegDeleteKeyValueW(HKEY_CURRENT_USER,key.c_str(),name(pane));
        else RegSetKeyValueW(HKEY_CURRENT_USER,key.c_str(),name(pane),REG_DWORD,&width,sizeof(width));
    }
    int fit(HWND h,Pane pane,int available) {
        int low=px(h,minimum(pane));
        return std::clamp(px(h,value(pane)),low,std::max(low,available-px(h,reserve(pane))));
    }
    Pane files() const {return localLog?Pane::history:Pane::stash;}
    Pane active(int control) const {
        return control==LOG_FILES && fileDivider.right?files():Pane::sidebar;
    }
    int displayed(Pane pane) const {return pane==Pane::sidebar?divider.left:localView.filesWidth;}
    void resize(HWND h,Pane pane,int width) {
        RECT r{};GetClientRect(h,&r);
        int space=r.right-(pane==Pane::sidebar?0:divider.right)-px(h,reserve(pane));
        int upper=std::clamp(MulDiv(space,96,GetDpiForWindow(h)),minimum(pane),limit);
        int next=std::clamp(width,minimum(pane),upper);
        if(next!=value(pane)){value(pane)=next;arrange(h);}
    }
    void step(HWND h,Pane pane,int delta) {
        if(delta) {
            int current=MulDiv(displayed(pane),96,GetDpiForWindow(h));
            if(delta>0 && current<value(pane))return;
            resize(h,pane,current+delta);
        } else {value(pane)=standard;arrange(h);}
        save(pane);
    }
} panes;

struct DividerDrag {
    bool active=false,online=false;
    Pane pane=Pane::sidebar;
    int startX=0,original=0,visible=0;
    bool begin(HWND h,LPARAM l,bool reset) {
        POINT point{short(LOWORD(l)),short(HIWORD(l))};
        bool files=PtInRect(&fileDivider,point)!=FALSE;
        if(!files && !PtInRect(&divider,point))return false;
        online=!localMode;
        pane=files?panes.files():Pane::sidebar;
        if(reset) {
            if(online){splitPercent=32;arrange(h);}
            else panes.step(h,pane,0);
            return true;
        }
        startX=point.x;
        original=online?splitPercent:panes.value(pane);
        visible=panes.displayed(pane);
        SetCapture(h);active=GetCapture()==h;
        return active;
    }
    void move(HWND h,int x) {
        if(online) {
            splitPercent=std::clamp(100*(x-splitStart)/splitWidth,24,72);
            arrange(h);
        } else if(x!=startX)panes.resize(h,pane,MulDiv(visible+x-startX,96,GetDpiForWindow(h)));
        else if(panes.value(pane)!=original){panes.value(pane)=original;arrange(h);}
    }
    void finish(HWND h,bool commit) {
        if(!std::exchange(active,false))return;
        if(GetCapture()==h)ReleaseCapture();
        if(!commit) {
            if(online)splitPercent=original;
            else panes.value(pane)=original;
            arrange(h);
        } else if(!online && original!=panes.value(pane))panes.save(pane);
    }
} dividerDrag;
