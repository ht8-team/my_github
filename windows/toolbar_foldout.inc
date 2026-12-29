// The picker remains a modal native dialog. Its non-activating companions
// cover only the workspace to either side and the visible dropdown buttons.
// Escape, IME input and the PR preview therefore keep the same focus owner.
struct ToolbarFoldout {
    HWND button=nullptr,left=nullptr,right=nullptr,repository=nullptr,branch=nullptr,worktree=nullptr;
    static LRESULT CALLBACK part(HWND window,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
        auto picker=GetWindow(window,GW_OWNER);
        auto item=reinterpret_cast<HWND>(data);
        bool available=item && !(GetWindowLongPtrW(item,GWL_STYLE)&WS_DISABLED);
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_SETCURSOR) {
            SetCursor(LoadCursorW(nullptr,item?IDC_HAND:IDC_ARROW));return TRUE;
        }
        if(msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN) {
            int target=available && msg==WM_LBUTTONDOWN?GetDlgCtrlID(item):IDCANCEL;
            SendMessageW(picker,WM_APP+73,target,0);
            return 0;
        }
        if(msg==WM_ERASEBKGND)return TRUE;
        if(msg==WM_PAINT || msg==WM_PRINTCLIENT) {
            PAINTSTRUCT paint{};
            DRAWITEMSTRUCT d{};
            d.hDC=msg==WM_PAINT?BeginPaint(window,&paint):HDC(w);
            GetClientRect(window,&d.rcItem);
            if(item) {
                d.CtlID=GetDlgCtrlID(item);d.hwndItem=item;
                if(!available)d.itemState=ODS_DISABLED;
                drawControl(GetParent(item),d);
            } else fill(d.hDC,d.rcItem,RGB(0,0,0));
            if(msg==WM_PAINT)EndPaint(window,&paint);
            return 0;
        }
        if(msg==WM_NCDESTROY)RemoveWindowSubclass(window,part,id);
        return DefSubclassProc(window,msg,w,l);
    }
    static HWND showPart(HWND picker,RECT area,HWND item=nullptr) {
        if(IsRectEmpty(&area))return nullptr;
        DWORD ex=WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
        if(!item)ex|=WS_EX_LAYERED;
        auto window=CreateWindowExW(ex,L"STATIC",nullptr,WS_POPUP|SS_NOTIFY,
            area.left,area.top,area.right-area.left,area.bottom-area.top,picker,nullptr,app,nullptr);
        if(!window)return nullptr;
        if(!SetWindowSubclass(window,part,1,reinterpret_cast<DWORD_PTR>(item)) ||
           (!item && !SetLayeredWindowAttributes(window,0,dark?128:102,LWA_ALPHA))) {
            DestroyWindow(window);return nullptr;
        }
        ShowWindow(window,SW_SHOWNOACTIVATE);
        return window;
    }
    void show(HWND picker,int anchor) {
        if(button)return;
        auto main=GetWindow(picker,GW_OWNER);
        button=GetDlgItem(main,anchor);
        SetPropW(button,L"MyGitHub.Foldout",picker);
        InvalidateRect(button,nullptr,FALSE);
        RECT body{},panel{},a{},b{};
        GetClientRect(main,&body);
        MapWindowPoints(main,nullptr,reinterpret_cast<POINT*>(&body),2);
        GetWindowRect(picker,&panel);
        GetWindowRect(GetDlgItem(main,REPOSITORY),&a);
        GetWindowRect(GetDlgItem(main,BRANCH_PICK),&b);
        // A clipped or off-screen owner must never shade another window.
        if(panel.top!=a.bottom || panel.bottom>body.bottom ||
           panel.left<body.left || panel.right>body.right)return;
        body.bottom=panel.bottom;
        if(titleBar.enabled) {
            left=showPart(picker,{body.left,panel.top,panel.left,body.bottom});
            right=showPart(picker,{panel.right,panel.top,body.right,body.bottom});
        }
        repository=showPart(picker,a,GetDlgItem(main,REPOSITORY));
        branch=showPart(picker,b,GetDlgItem(main,BRANCH_PICK));
        auto tree=GetDlgItem(main,WORKTREE_PICK);
        if(IsWindowVisible(tree)) {
            RECT area{};GetWindowRect(tree,&area);
            worktree=showPart(picker,area,tree);
        }
    }
    void close() {
        for(auto item:{left,right,repository,branch,worktree})if(item && IsWindow(item))DestroyWindow(item);
        left=right=repository=branch=worktree=nullptr;
        if(button && IsWindow(button)) {
            RemovePropW(button,L"MyGitHub.Foldout");
            InvalidateRect(button,nullptr,FALSE);
        }
        button=nullptr;
    }
};

void drawMergeLabel(HWND item,HDC dc,RECT r,const std::wstring& caption,COLORREF fg) {
    auto u=[&](int n){return px(item,n);};
    auto split=caption.find(L' ')+1;
    auto intro=caption.substr(0,split),name=caption.substr(split);
    int leading=labelWidth(dc,intro,compactFont);
    int width=u(21)+leading+labelWidth(dc,name,compactBold);
    int x=std::max<int>(u(8),(r.right-width)/2);
    glyph(dc,BRANCH_MERGE,x,(r.bottom-u(16))/2,u(16),fg);
    r.left=x+u(21);r.right-=u(8);
    label(dc,r,intro,compactFont,fg);
    r.left+=leading;
    label(dc,r,name,compactBold,fg);
}
