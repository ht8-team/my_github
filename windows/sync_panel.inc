// A child dialog shares the workspace theme and stays inside the client area.
// Keep its context separate from transient diff and history workers.
struct SyncPanel {
    struct Row {
        int id,icon;
        std::wstring title,detail,shortcut;
        bool available=true;
    };
    HWND panel=nullptr,anchor=nullptr;
    std::vector<Row> items;
    std::string folder,owner;
    std::wstring repository,route,branches;
    Json version,origin;
    ULONGLONG nextUpdate=0;
    bool open() const {return panel && IsWindowVisible(panel);}
    bool current() const {
        return localMode && !fetching.job && !cloning.job && !desktop.busy() && localView.syncMenu &&
            folder==desktop.path && owner==recentOwner() && version==desktop.version && origin==desktop.origin;
    }
    void close(bool restore=true) {
        if(!open() || !RemovePropW(anchor,L"MyGitHub.SyncPanel"))return;
        ShowWindow(panel,SW_HIDE);
        InvalidateRect(anchor,nullptr,FALSE);
        if(restore && IsWindowVisible(anchor) && IsWindowEnabled(anchor))SetFocus(anchor);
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
           (msg==WM_COMMAND && HIWORD(w)==BN_CLICKED && LOWORD(w)!=SYNC_MORE))
            close(false);
    }
    void tick(HWND h) {
        if(open() && !current())close(false);
        auto now=GetTickCount64();
        if(fetching.visible() || now<nextUpdate)return;
        nextUpdate=now+15000;
        if(!localMode || !localView.syncMenu || !localView.lastFetched ||
           desktop.origin.contains("branch") || desktop.origin.value("syncBlocked",false))return;
        auto title=localView.fetchLabel();
        if(title!=localView.syncTitle) {
            localView.syncTitle=std::move(title);
            InvalidateRect(GetDlgItem(h,RELOAD),nullptr,FALSE);
        }
    }
    void collect() {
        folder=desktop.path;owner=recentOwner();version=desktop.version;origin=desktop.origin;
        repository=wide(origin.value("repo",""));
        bool ssh=selected>=0 && accounts.at(selected).contains("sshRepo");
        route=selected<0?L"匿名访问  ·  直连":wide(display(accounts.at(selected)))+L"  ·  "+
            (ssh?L"SSH 档案":routeName(accounts.at(selected)));
        auto target=desktop.syncBranch();
        auto remote=L"origin/"+wide(target);
        if(localView.detached)branches=L"分离 HEAD  ·  "+wide(version.value("head","").substr(0,8));
        else if(target.empty())branches=L"请核对 origin 跟踪分支设置";
        else if(version.value("head","").empty())branches=L"尚无本地提交";
        else {
            branches=wide(version.value("branch",""))+L"   ↔   "+remote;
            if(origin.value("ahead",-1)==0 && origin.value("behind",-1)==0)branches+=L"   ·   已同步";
        }
        items.clear();
        items.push_back({GIT_FETCH,RELOAD,L"抓取 origin",ssh?L"请先选择 OAuth 或 Token 账号":L"更新远程跟踪分支，保留本地更改",L"Ctrl+Shift+T",!ssh});
        if(!target.empty() && !localView.detached) {
            auto behind=origin.value("behind",0),ahead=origin.value("ahead",0);
            if(behind>0)items.push_back({SYNC_INCOMING,GIT_PULL,L"查看待拉取的 "+displayCount(behind)+L" 个提交",
                L"仅 "+remote+L" 上的提交",L""});
            if(ahead>0)items.push_back({SYNC_OUTGOING,GIT_PUSH,L"查看待推送的 "+displayCount(ahead)+L" 个提交",
                L"仅本地 "+wide(version.value("branch",""))+L" 上的提交",L""});
            if(behind>0 || ahead>0)items.push_back({SYNC_PREVIEW,LOCAL_CHANGES,L"预览同步文件…",
                L"按方向查看已提交的文件差异",L""});
        }
        items.push_back({RELOAD,LOCAL_HISTORY,L"刷新本地状态",L"重新读取工作区和本机引用",L"F5"});
    }
    void focus(int id,int delta) {
        int n=int(items.size()),index=delta>0?-1:0;
        for(int i=0;i<n;++i)if(items[i].id==id)index=i;
        for(int i=0;i<n;++i) {
            index=(index+delta+n)%n;
            if(items[index].available){SetFocus(GetDlgItem(panel,items[index].id));return;}
        }
    }
    void choose(int id) {
        if(!open())return;
        if(!current()){close(false);return;}
        if(std::none_of(items.begin(),items.end(),[&](const Row& row){return row.id==id && row.available;}))return;
        auto h=GetParent(panel);
        close();
        if(id==SYNC_INCOMING || id==SYNC_OUTGOING)
            desktop.compareHistory(h,"origin/"+desktop.syncBranch(),id==SYNC_INCOMING,true);
        else SendMessageW(h,WM_COMMAND,id,0);
    }
    void paint(HDC dc) const {
        RECT r{};GetClientRect(panel,&r);
        auto u=[&](int n){return px(panel,n);};
        fill(dc,r,border());InflateRect(&r,-1,-1);fill(dc,r,canvas);
        int right=r.right-u(12);
        int split=right-std::min<int>(r.right/2,labelWidth(dc,route,uiFonts(panel).compactFont));
        label(dc,{u(12),u(7),split-u(8),u(27)},repository,uiFonts(panel).compactBold,ink);
        label(dc,{split,u(7),right,u(27)},route,uiFonts(panel).compactFont,muted,DT_RIGHT);
        label(dc,{u(12),u(27),right,u(47)},branches,uiFonts(panel).compactBold,accent);
        label(dc,{u(12),u(47),right,u(67)},localView.fetchLabel(true),uiFonts(panel).smallFont,muted);
        fill(dc,{1,u(74)-1,r.right,u(74)},border());
    }
    void draw(const DRAWITEMSTRUCT& d) const {
        for(auto& row:items)if(row.id==int(d.CtlID)) {
            auto u=[&](int n){return px(panel,n);};
            auto dc=d.hDC;auto r=d.rcItem;
            bool focus=GetFocus()==d.hwndItem;
            bool hot=row.available && (focus || hovered==d.hwndItem || (d.itemState&ODS_SELECTED));
            fill(dc,r,hot?highlight:surface);
            if(focus)fill(dc,{0,0,u(3),r.bottom},blue);
            glyph(dc,row.icon,u(12),r.bottom/2-u(8),u(16),hot?accent:muted);
            int right=r.right-u(12);
            label(dc,{u(38),u(6),right-labelWidth(dc,row.shortcut,uiFonts(panel).compactFont)-u(6),u(27)},
                row.title,uiFonts(panel).compactBold,hot?accent:row.available?ink:muted);
            label(dc,{u(38),u(6),right,u(27)},row.shortcut,uiFonts(panel).compactFont,muted,DT_RIGHT);
            label(dc,{u(38),u(26),right,u(47)},row.detail,uiFonts(panel).smallFont,muted);
            fill(dc,{0,r.bottom-1,r.right,r.bottom},border());
            return;
        }
    }
    static LRESULT CALLBACK key(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto& self=*reinterpret_cast<SyncPanel*>(data);
        if(trackButtonHover(item,msg))return TRUE;
        if(msg==WM_KILLFOCUS && HWND(w)!=self.anchor && !IsChild(self.panel,HWND(w)))self.close(false);
        if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS)InvalidateRect(item,nullptr,FALSE);
        if((msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && (w==VK_ESCAPE || w==VK_RETURN || w==VK_TAB ||
           w==VK_UP || w==VK_DOWN || w==VK_HOME || w==VK_END || w==VK_F5)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(w==VK_ESCAPE)self.close();
            else if(w==VK_RETURN || w==VK_F5) {
                if(!(l&(1L<<30)))self.choose(w==VK_F5?RELOAD:GetDlgCtrlID(item));
            } else self.focus(w==VK_HOME || w==VK_END?0:GetDlgCtrlID(item),
                w==VK_UP || w==VK_END || (w==VK_TAB && GetKeyState(VK_SHIFT)<0)?-1:1);
            return 0;
        }
        return DefSubclassProc(item,msg,w,l);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<SyncPanel*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<SyncPanel*>(l);self->panel=h;SetWindowLongPtrW(h,DWLP_USER,l);
            SetWindowTextW(h,L"同步操作");
            for(int id:{GIT_FETCH,SYNC_INCOMING,SYNC_OUTGOING,SYNC_PREVIEW,RELOAD})SetWindowSubclass(GetDlgItem(h,id),key,1,l);
            return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_NCDESTROY){self->panel=self->anchor=nullptr;return FALSE;}
        if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT){self->paint(HDC(w));return TRUE;}
        if(msg==WM_DRAWITEM){self->draw(*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
        if(msg==WM_COMMAND && HIWORD(w)==BN_CLICKED) {
            if(LOWORD(w)==IDCANCEL)self->close();else self->choose(LOWORD(w));
            return TRUE;
        }
        return FALSE;
    }
    void toggle(HWND h,bool last=false) {
        if(fetching.visible())return;
        if(open()){close();return;}
        anchor=GetDlgItem(h,SYNC_MORE);
        if(!localMode || desktop.busy() || !localView.syncMenu || !IsWindowVisible(anchor) || !IsWindowEnabled(anchor))return;
        diffPanel.close(false);
        if(!panel && !CreateDialogParamW(app,MAKEINTRESOURCEW(SYNC_PANEL),h,proc,(LPARAM)this))return;
        collect();
        auto u=[&](int n){return px(h,n);};
        RECT client{},button{};GetClientRect(h,&client);GetWindowRect(anchor,&button);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&button),2);
        int width=std::min<int>(client.right,u(348)),y=button.bottom;
        int x=std::clamp<int>(button.right-width,0,client.right-width);
        for(int id:{SYNC_INCOMING,SYNC_OUTGOING,SYNC_PREVIEW})ShowWindow(GetDlgItem(panel,id),SW_HIDE);
        int top=u(74);
        for(auto& row:items) {
            auto item=GetDlgItem(panel,row.id);
            set(panel,row.id,row.title+L"  "+row.detail);
            EnableWindow(item,row.available);
            SetWindowPos(item,nullptr,1,top,width-2,u(53),SWP_SHOWWINDOW|SWP_NOZORDER|SWP_NOACTIVATE);
            top+=u(53);
        }
        if(!SetPropW(anchor,L"MyGitHub.SyncPanel",panel))return;
        InvalidateRect(anchor,nullptr,FALSE);
        SetWindowPos(panel,HWND_TOP,x,y,width,top,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        focus(0,last?-1:1);
        RedrawWindow(panel,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
} syncPanel;
