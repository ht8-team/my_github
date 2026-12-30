// This popover projects the current list counts. The owner remains the only
// place that changes the filter, selected file, and pending diff request.
struct FilterPanel {
    HWND panel=nullptr,anchor=nullptr,prior=nullptr;
    static constexpr int order[]={CF_INCLUDED,CF_EXCLUDED,CF_NEW,CF_MODIFIED,CF_DELETED,
        CF_CONFLICT,CF_STAGED,CF_WORKTREE,CF_CLEAR,IDCANCEL};
    bool open() const {return panel && IsWindowVisible(panel);}
    void close(bool restore=true) {
        if(!open() || !RemovePropW(anchor,L"MyGitHub.FilterPanel"))return;
        ShowWindow(panel,SW_HIDE);
        InvalidateRect(anchor,nullptr,FALSE);
        if(restore && IsWindowVisible(prior) && IsWindowEnabled(prior))SetFocus(prior);
    }
    void outside(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(!panel)return;
        if(msg==WM_PARENTNOTIFY && (LOWORD(w)==WM_LBUTTONDOWN || LOWORD(w)==WM_RBUTTONDOWN) && open()) {
            POINT p{short(LOWORD(l)),short(HIWORD(l))};ClientToScreen(h,&p);
            RECT box{},button{};GetWindowRect(panel,&box);GetWindowRect(anchor,&button);
            if(!PtInRect(&box,p) && !PtInRect(&button,p))close(false);
        }
        if(msg==WM_SIZE || msg==WM_DPICHANGED || msg==WM_CANCELMODE || msg==WM_DROPFILES ||
           msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE) ||
           (msg==WM_COMMAND && LOWORD(w)!=CF_OPTIONS && (HIWORD(w)==BN_CLICKED ||
              (LOWORD(w)==CF_QUERY && HIWORD(w)==EN_CHANGE))))close(false);
    }
    void focus(int id,int delta) const {
        int n=int(std::size(order)),index=delta>0?-1:0;
        for(int i=0;i<n;++i)if(order[i]==id)index=i;
        for(int i=0;i<n;++i) {
            index=(index+delta+n)%n;
            auto item=GetDlgItem(panel,order[index]);
            if(IsWindowEnabled(item)){SetFocus(item);return;}
        }
    }
    static constexpr int rowTop(int id) {
        return 39+28*(id-CF_INCLUDED)+(id>=CF_NEW?10:0)+(id>=CF_STAGED?10:0);
    }
    static constexpr int footer=288,height=footer+38;
    void paint(HDC dc) const {
        auto u=[&](int n){return px(panel,n);};
        RECT r{};GetClientRect(panel,&r);
        fill(dc,r,border());InflateRect(&r,-1,-1);fill(dc,r,surface);
        fill(dc,{1,1,r.right,u(34)},canvas);
        label(dc,{u(13),1,u(100),u(34)},L"筛选条件",uiFonts(panel).compactBold,ink);
        label(dc,{u(100),1,r.right-u(37),u(34)},displayCount(changeList.indices.size())+L" / "+
            displayCount(rows.size())+L" 项",uiFonts(panel).smallFont,muted,DT_RIGHT);
        for(int y:{34,footer})fill(dc,{1,u(y),r.right,u(y)+1},border());
        for(int y:{rowTop(CF_NEW)-5,rowTop(CF_STAGED)-5})fill(dc,{u(12),u(y),r.right-u(12),u(y)+1},border());
    }
    void draw(HWND item,HDC dc) const {
        auto u=[&](int n){return px(panel,n);};
        int id=GetDlgCtrlID(item);
        RECT r{};GetClientRect(item,&r);
        int mid=r.bottom/2;
        bool focused=GetFocus()==item,enabled=IsWindowEnabled(item);
        bool hot=enabled && (focused || hovered==item || (SendMessageW(item,BM_GETSTATE,0,0)&BST_PUSHED));
        fill(dc,r,hot?highlight:id==IDCANCEL?canvas:surface);
        if(id==IDCANCEL)glyph(dc,DIFF_CLOSE,(r.right-u(16))/2,mid-u(8),u(16),hot?accent:muted);
        else if(id==CF_CLEAR)label(dc,r,L"清除所有筛选条件",uiFonts(panel).compactFont,enabled?accent:muted,DT_CENTER);
        else {
            bool on=IsDlgButtonChecked(panel,id)==BST_CHECKED;
            tickBox(panel,dc,u(9),mid,on,false,false);
            label(dc,{u(31),0,r.right-u(65),r.bottom},ChangeList::optionName(id),uiFonts(panel).compactFont,on?accent:ink);
            label(dc,{r.right-u(63),0,r.right-u(10),r.bottom},displayCount(changeList.counts[id-CF_INCLUDED]),
                uiFonts(panel).smallFont,on?accent:muted,DT_RIGHT);
        }
        if(focused)fill(dc,{0,u(3),u(2),r.bottom-u(3)},blue);
    }
    static LRESULT CALLBACK input(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto& self=*reinterpret_cast<FilterPanel*>(data);
        if(trackButtonHover(item,msg))return TRUE;
        if(msg==WM_PAINT || msg==WM_PRINTCLIENT) {
            PAINTSTRUCT paint{};
            auto dc=msg==WM_PAINT?BeginPaint(item,&paint):HDC(w);
            self.draw(item,dc);
            if(msg==WM_PAINT)EndPaint(item,&paint);
            return 0;
        }
        if(msg==WM_KILLFOCUS && HWND(w)!=self.anchor && !IsChild(self.panel,HWND(w)))self.close(false);
        if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS)InvalidateRect(item,nullptr,FALSE);
        if((msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && (w==VK_ESCAPE || w==VK_RETURN || w==VK_TAB ||
           w==VK_UP || w==VK_DOWN || w==VK_HOME || w==VK_END)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(w==VK_ESCAPE)self.close();
            else if(w==VK_RETURN) {
                if(!(l&(1L<<30)))SendMessageW(item,BM_CLICK,0,0);
            } else self.focus(w==VK_HOME || w==VK_END?0:GetDlgCtrlID(item),
                w==VK_UP || w==VK_END || (w==VK_TAB && GetKeyState(VK_SHIFT)<0)?-1:1);
            return 0;
        }
        return DefSubclassProc(item,msg,w,l);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<FilterPanel*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<FilterPanel*>(l);self->panel=h;SetWindowLongPtrW(h,DWLP_USER,l);
            SetWindowTextW(h,L"变更筛选条件");
            for(int id:order)SetWindowSubclass(GetDlgItem(h,id),input,1,l);
            return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_NCDESTROY){self->panel=self->anchor=self->prior=nullptr;return FALSE;}
        if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT){self->paint(HDC(w));return TRUE;}
        if(msg!=WM_COMMAND || HIWORD(w)!=BN_CLICKED || !self->open())return FALSE;
        int id=LOWORD(w);
        if(id==IDCANCEL){self->close();return TRUE;}
        if((id<CF_INCLUDED || id>CF_WORKTREE) && id!=CF_CLEAR)return FALSE;
        if(!IsWindowEnabled(GetDlgItem(h,id)))return TRUE;
        self->close(false);
        SendMessageW(GetParent(h),WM_COMMAND,id,0);
        return TRUE;
    }
    // Fall back to the native menu if there is no room below the field.
    bool toggle(HWND h) {
        if(open()){close();return true;}
        anchor=GetDlgItem(h,CF_OPTIONS);
        if(!IsWindowVisible(anchor) || !IsWindowEnabled(anchor))return true;
        prior=GetFocus()==GetDlgItem(h,CF_QUERY)?GetFocus():anchor;
        auto u=[&](int n){return px(h,n);};
        RECT client{},button{};GetClientRect(h,&client);GetWindowRect(anchor,&button);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&button),2);
        int width=u(236),y=button.bottom+u(4);
        if(button.left+width>client.right || y+u(height)>client.bottom)return false;
        diffPanel.close(false);
        if(!panel && !CreateDialogParamW(app,MAKEINTRESOURCEW(CF_PANEL),h,proc,(LPARAM)this))return false;
        int first=0;
        for(int id=CF_INCLUDED;id<=CF_WORKTREE;++id) {
            bool on=changeList.selectedOption(id);
            if(on && !first)first=id;
            set(panel,id,std::wstring(ChangeList::optionName(id))+L" ("+displayCount(changeList.counts[id-CF_INCLUDED])+L")");
            CheckDlgButton(panel,id,on?BST_CHECKED:BST_UNCHECKED);
            MoveWindow(GetDlgItem(panel,id),u(5),u(rowTop(id)),width-u(10),u(28),FALSE);
        }
        MoveWindow(GetDlgItem(panel,IDCANCEL),width-u(32),u(4),u(26),u(26),FALSE);
        MoveWindow(GetDlgItem(panel,CF_CLEAR),u(5),u(footer+4),width-u(10),u(30),FALSE);
        enabled(panel,CF_CLEAR,changeList.active());
        if(!SetPropW(anchor,L"MyGitHub.FilterPanel",panel))return false;
        InvalidateRect(anchor,nullptr,FALSE);
        SetWindowPos(panel,HWND_TOP,button.left,y,width,u(height),SWP_SHOWWINDOW|SWP_NOACTIVATE);
        SetFocus(GetDlgItem(panel,first?first:CF_INCLUDED));
        RedrawWindow(panel,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
        return true;
    }
} filterPanel;
