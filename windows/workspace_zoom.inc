// Only the workspace and actual child windows follow app zoom. Owned dialogs
// have fixed resource layouts and continue to use the native DPI.
struct WorkspaceZoom {
    HWND window=nullptr;
    int requested=100,percent=100;
    ULONGLONG until=0;
    bool applies(HWND h) const {
        return window && (h==window || GetAncestor(h,GA_ROOT)==window);
    }
    int fit(HWND h) const {
        RECT r{};GetClientRect(h,&r);
        auto dpi=GetDpiForWindow(h);
        int available=100;
        for(int value:prefs::zoomLevels) {
            if(value>requested)break;
            if(value>100 && (r.right<MulDiv(800,dpi*value,9600) || r.bottom<MulDiv(500,dpi*value,9600)))break;
            available=value;
        }
        return available;
    }
    static int shortcut(WPARAM key) {
        if(GetKeyState(VK_CONTROL)>=0 || GetKeyState(VK_MENU)<0)return 0;
        if(key==VK_OEM_PLUS || key==VK_ADD)return VIEW_ZOOM_IN;
        if(GetKeyState(VK_SHIFT)<0)return 0;
        if(key==VK_OEM_MINUS || key==VK_SUBTRACT)return VIEW_ZOOM_OUT;
        if(key=='0' || key==VK_NUMPAD0)return VIEW_ZOOM_RESET;
        return 0;
    }
    std::wstring caption() const {
        auto value=std::to_wstring(percent)+L"%";
        if(percent!=requested)value+=L"  ·  目标 "+std::to_wstring(requested)+L"%";
        return value;
    }
    void hide(HWND h) {
        until=0;
        ShowWindow(GetDlgItem(h,ZOOM_HINT),SW_HIDE);
    }
    void resize(HWND h);
    void change(HWND h,int command);
} workspaceZoom;

int workspaceDpi(HWND h) {
    return GetDpiForWindow(h)*(workspaceZoom.applies(h)?workspaceZoom.percent:100);
}
int px(HWND h,int n){return MulDiv(n,workspaceDpi(h),9600);}
int unpx(HWND h,int n){return MulDiv(n,9600,workspaceDpi(h));}

struct FontMetrics {
    int compact=0,body=0,code=0;
};
struct FontSet {
    FontMetrics metrics;
    HFONT heading{},mono{},emojiFont{},cleanFont{},bodyFont{},smallFont{},brandFont{},cloneFont{},aliasFont{},compactFont{},compactBold{};
    void release() {
        for(auto f:{heading,mono,emojiFont,cleanFont,bodyFont,smallFont,brandFont,cloneFont,aliasFont,compactFont,compactBold})
            if(f)DeleteObject(f);
        *this={};
    }
} dialogFonts,workspaceFonts;
const FontSet& uiFonts(HWND h){return workspaceZoom.applies(h)?workspaceFonts:dialogFonts;}
auto& [dialogMetrics,heading,mono,emojiFont,cleanFont,bodyFont,smallFont,brandFont,cloneFont,aliasFont,compactFont,compactBold]=dialogFonts;
