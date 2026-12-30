// The menu changes a local preference only. The adjacent action always
// rechecks the current origin and branch before dispatching the command.
struct CleanPullMenu {
    bool open=false;
    unsigned revision=0;
    std::string owner,folder,url;
    int pressed=-1;
    static const wchar_t* title(int index) {
        return index?L"创建拉取请求":L"预览拉取请求";
    }
    static const wchar_t* note(int index) {
        return index?L"在 GitHub 网页中填写并确认":L"在本地查看提交和文件差异";
    }
    bool available(HWND h) const {
        if(!localMode || localLog || localView.stash || localView.merging() || localView.detached || hasCurrentPull() ||
           !rows.empty() || desktop.busy() || !desktop.version.is_object() || localView.suggestions.empty() ||
           !IsWindowVisible(GetDlgItem(h,EMPTY_PR_MORE)))return false;
        auto& row=localView.suggestions.front();
        return !row.compareUrl.empty() && row.compareUrl==pullCompareUrl();
    }
    bool current(HWND h) const {
        return open && revision==desktop.revision && owner==recentOwner() && folder==desktop.path &&
            available(h) && url==localView.suggestions.front().compareUrl;
    }
    void close(HWND h,bool restore) {
        if(!open)return;
        open=false;pressed=-1;
        auto list=GetDlgItem(h,EMPTY_PR_CHOICES);
        if(GetCapture()==list)ReleaseCapture();
        if(restore && IsWindowVisible(GetDlgItem(h,EMPTY_PR_MORE)))SetFocus(GetDlgItem(h,EMPTY_PR_MORE));
        ShowWindow(list,SW_HIDE);
        InvalidateRect(GetDlgItem(h,EMPTY_PR_MORE),nullptr,FALSE);
    }
    void toggle(HWND h) {
        if(open){close(h,true);return;}
        if(!available(h))return;
        auto list=GetDlgItem(h,EMPTY_PR_CHOICES);
        RECT anchor{};GetWindowRect(GetDlgItem(h,EMPTY_PR_MORE),&anchor);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&anchor),2);
        int height=std::max(px(h,52),2*uiFonts(h).metrics.compact+px(h,12));
        int width=px(h,288),y=anchor.bottom+px(h,12);
        if(y+2*height>footerTop(h))y=anchor.top-px(h,12)-2*height;
        send(h,EMPTY_PR_CHOICES,LB_RESETCONTENT);
        send(h,EMPTY_PR_CHOICES,LB_SETITEMHEIGHT,0,height);
        for(int i:{0,1})send(h,EMPTY_PR_CHOICES,LB_ADDSTRING,0,(LPARAM)title(i));
        send(h,EMPTY_PR_CHOICES,LB_SETCURSEL,preferences.webPullSuggestion);
        revision=desktop.revision;owner=recentOwner();folder=desktop.path;
        url=localView.suggestions.front().compareUrl;
        open=true;
        SetWindowPos(list,HWND_TOP,anchor.right-width,y,width,2*height,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        SetFocus(list);
        InvalidateRect(GetDlgItem(h,EMPTY_PR_MORE),nullptr,FALSE);
    }
    void accept(HWND h,int index) {
        bool valid=current(h) && (index==0 || index==1);
        close(h,true);
        if(!valid)return;
        if(bool(index)!=preferences.webPullSuggestion) {
            try {
                auto next=preferences;
                next.webPullSuggestion=index==1;
                if(optionsUnavailable)throw std::runtime_error("settings");
                next.save(settingsFolder(),preferences);
                preferences=std::move(next);
            } catch(const std::exception&) {
                set(h,STATUS,L"无法保存拉取请求操作，请检查本机选项是否已被其他窗口修改。");
                return;
            }
            desktop.suggest(h);
            arrange(h);
        }
        SetFocus(GetDlgItem(h,EMPTY_ACTION));
    }
    void outside(HWND h,UINT msg,WPARAM w) {
        if(!open)return;
        if(msg==WM_SIZE || msg==WM_DPICHANGED || msg==WM_CANCELMODE || msg==WM_DROPFILES ||
           msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE) ||
           (msg==WM_COMMAND && !HIWORD(w) && LOWORD(w)!=EMPTY_PR_CHOICES && LOWORD(w)!=EMPTY_PR_MORE) ||
           (msg==WM_TIMER && !current(h)))close(h,false);
    }
    std::optional<LRESULT> input(HWND h,HWND item,int id,UINT msg,WPARAM w,LPARAM l) {
        bool key=msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN || msg==WM_GETDLGCODE;
        if(id!=EMPTY_PR_CHOICES) {
            if(key && (w==VK_F4 || w==VK_DOWN) && available(h)) {
                if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE;
                if(!(l&(1L<<30)))toggle(h);
                return 0;
            }
            return {};
        }
        if(!open)return {};
        if(msg==WM_KILLFOCUS && HWND(w)!=GetDlgItem(h,EMPTY_PR_MORE))close(h,false);
        if(key && (w==VK_ESCAPE || w==VK_RETURN || w==VK_SPACE || w==VK_F4 || w==VK_TAB ||
                   w==VK_UP || w==VK_DOWN || w==VK_HOME || w==VK_END)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE;
            if(w==VK_RETURN || w==VK_SPACE)accept(h,int(send(h,id,LB_GETCURSEL)));
            else if(w==VK_ESCAPE || w==VK_F4 || w==VK_TAB)close(h,true);
            else send(h,id,LB_SETCURSEL,w==VK_DOWN || w==VK_END);
            return 0;
        }
        if(msg==WM_CHAR)return 0;
        if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP) {
            auto hit=send(h,id,LB_ITEMFROMPOINT,0,l);
            int index=HIWORD(hit)?-1:LOWORD(hit);
            if(index>=0)send(h,id,LB_SETCURSEL,index);
            if(msg==WM_LBUTTONDOWN){pressed=index;SetCapture(item);}
            if(msg==WM_LBUTTONUP) {
                int start=std::exchange(pressed,-1);
                if(GetCapture()==item)ReleaseCapture();
                if(index>=0 && index==start)accept(h,index);
            }
            return 0;
        }
        if(msg==WM_CAPTURECHANGED)pressed=-1;
        return {};
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) {
        if(d.itemID>1)return;
        auto dc=d.hDC;auto r=d.rcItem;
        auto u=[&](int n){return px(h,n);};
        bool active=(d.itemState&ODS_SELECTED)!=0;
        int mid=(r.top+r.bottom)/2;
        fill(dc,r,active?highlight:surface);
        fill(dc,{r.left,r.top,r.right,r.top+1},border());
        fill(dc,{r.left,r.top,r.left+1,r.bottom},border());
        fill(dc,{r.right-1,r.top,r.right,r.bottom},border());
        if(d.itemID)fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
        if(d.itemID==unsigned(preferences.webPullSuggestion)) {
            Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::Pen pen(rgb(accent),float(u(2)));
            Gdiplus::Point check[]={{u(12),mid},{u(16),mid+u(4)},{u(24),mid-u(5)}};
            g.DrawLines(&pen,check,3);
        }
        label(dc,{u(35),r.top+u(3),r.right-u(8),mid},title(d.itemID),uiFonts(h).compactBold,ink);
        label(dc,{u(35),mid,r.right-u(8),r.bottom-u(3)},note(d.itemID),uiFonts(h).compactFont,muted);
    }
} cleanPull;

void updatePullSuggestions(HWND h) {
    if(!localMode || localLog || !rows.empty() || localView.stash || localView.merging() ||
       cloning.job || !desktop.version.is_object())return;
    bool focused=GetFocus()==GetDlgItem(h,EMPTY_ACTION) || GetFocus()==GetDlgItem(h,EMPTY_PR_MORE) ||
        GetFocus()==GetDlgItem(h,EMPTY_PR_CHOICES);
    if(cleanPull.open && !cleanPull.current(h))cleanPull.close(h,false);
    desktop.suggest(h);
    arrange(h);
    if(focused && !IsWindowVisible(GetDlgItem(h,EMPTY_ACTION)) && IsWindowEnabled(h))
        SetFocus(GetDlgItem(h,IsWindowVisible(GetDlgItem(h,BRANCH_BADGE))?BRANCH_BADGE:BRANCH_PICK));
}
