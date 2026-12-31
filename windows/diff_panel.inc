// A child dialog keeps the diff live and accepts ordinary keyboard navigation.
// Layout changes only remap the patch. Whitespace changes go through the
// owner's existing asynchronous preview path, never through an index operation.
struct DiffPanel {
    HWND panel=nullptr,anchor=nullptr;
    PatchView* view=nullptr;
    bool interactive=false,temporary=false;
    bool open() const {return panel && IsWindowVisible(panel);}
    void close(bool restore=true) {
        if(!open())return;
        RemovePropW(anchor,L"MyGitHub.DiffPanel");
        ShowWindow(panel,SW_HIDE);
        InvalidateRect(anchor,nullptr,FALSE);
        if(restore && IsWindowEnabled(anchor) && IsWindowVisible(anchor))SetFocus(anchor);
    }
    void outside(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(!panel)return;
        if(msg==WM_PARENTNOTIFY && (LOWORD(w)==WM_LBUTTONDOWN || LOWORD(w)==WM_RBUTTONDOWN)) {
            POINT p{short(LOWORD(l)),short(HIWORD(l))};ClientToScreen(h,&p);
            RECT box{},button{};GetWindowRect(panel,&box);GetWindowRect(anchor,&button);
            if(!PtInRect(&box,p) && !PtInRect(&button,p))close(false);
        }
        if(msg==WM_SIZE || msg==WM_DPICHANGED || msg==WM_CANCELMODE || msg==WM_DROPFILES ||
           msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE))
            close(false);
    }
    void sync(bool split,bool hide,bool colors) const {
        if(!panel)return;
        set(panel,DIFF_FIND,view && view->selectedQuery()?L"查找所选代码":L"在差异中查找");
        enabled(panel,DIFF_REVIEW,view && !view->review.edits.empty() && !view->transition.deadline);
        CheckDlgButton(panel,DIFF_SYNTAX,colors?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(panel,DIFF_SPACE,hide?BST_CHECKED:BST_UNCHECKED);
        CheckRadioButton(panel,DIFF_UNIFIED,DIFF_SPLIT,split?DIFF_SPLIT:DIFF_UNIFIED);
        InvalidateRect(panel,nullptr,TRUE);
        InvalidateRect(anchor,nullptr,FALSE);
    }
    void remember(prefs::DiffPage page,int command=DIFF_SPACE) {
        // A concurrent editor or an unreadable file must not prevent revealing
        // hidden lines. Keep the session usable and leave that file untouched.
        auto draft=preferences;
        if(command==DIFF_SYNTAX)draft.highlightCode=patchView.highlightCode;
        else if(command==DIFF_UNIFIED || command==DIFF_SPLIT)draft.split=localView.splitDiff;
        else draft.hideSpace[page]=localView.filters[page];
        try {
            if(optionsUnavailable)throw std::runtime_error("选项不可读");
            if(draft!=preferences)draft.save(settingsFolder(),preferences);
            preferences=std::move(draft);
            temporary=preferences.hideSpace!=localView.filters || localView.splitDiff!=preferences.split ||
                preferences.highlightCode!=patchView.highlightCode;
        } catch(...) {temporary=true;}
    }
    int displayTop() const {return interactive?128:91;}
    void paint(HDC dc) const {
        auto u=[&](int n){return px(panel,n);};
        RECT r{};GetClientRect(panel,&r);
        fill(dc,r,border());InflateRect(&r,-1,-1);fill(dc,r,surface);
        auto line=[&](int y){fill(dc,{r.left,u(y),r.right,u(y)+1},border());};
        auto textRow=[&](int top,const wchar_t* value,HFONT font,COLORREF color) {
            label(dc,{u(14),u(top),r.right-u(10),u(top+20)},value,font,color);
        };
        textRow(7,L"差异选项",uiFonts(panel).compactBold,ink);
        if(temporary)label(dc,{u(94),u(7),r.right-u(14),u(27)},L"未保存 · 仅本次有效",uiFonts(panel).smallFont,muted,DT_RIGHT);
        line(34);
        textRow(42,L"空白字符",uiFonts(panel).compactBold,ink);
        if(interactive) {
            textRow(87,L"隐藏空白时，无法单独操作行或块。",uiFonts(panel).smallFont,muted);
            textRow(104,L"整文件操作仍会包含空白变更。",uiFonts(panel).smallFont,muted);
        }
        textRow(displayTop(),L"差异显示方式",uiFonts(panel).compactBold,ink);
        line(displayTop()+103);
    }
    static LRESULT CALLBACK key(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto& self=*reinterpret_cast<DiffPanel*>(data);
        int id=GetDlgCtrlID(item);
        if(msg==WM_KILLFOCUS && HWND(w)!=self.anchor && !IsChild(self.panel,HWND(w)))self.close(false);
        if(msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN)return DefSubclassProc(item,msg,w,l);
        bool radio=id==DIFF_UNIFIED || id==DIFF_SPLIT;
        bool arrow=radio && (w==VK_LEFT || w==VK_RIGHT || w==VK_UP || w==VK_DOWN);
        bool search=w=='F' && GetKeyState(VK_CONTROL)<0;
        if(w==VK_F7 && GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0 &&
           IsWindowEnabled(GetDlgItem(self.panel,DIFF_REVIEW))) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(!(l&(1L<<30))) {
                self.close(false);
                SendMessageW(GetParent(self.panel),WM_COMMAND,GetKeyState(VK_SHIFT)<0?REVIEW_PREV:REVIEW_NEXT,0);
            }
            return 0;
        }
        if(!arrow && !search && w!=VK_TAB && w!=VK_ESCAPE && w!=VK_RETURN)
            return DefSubclassProc(item,msg,w,l);
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(w==VK_ESCAPE)self.close();
        else if(w==VK_TAB) {
            int checked=IsDlgButtonChecked(self.panel,DIFF_SPLIT)==BST_CHECKED?DIFF_SPLIT:DIFF_UNIFIED;
            int group=id==DIFF_SPACE?0:radio?1:id==DIFF_SYNTAX?2:id==DIFF_FIND?3:4;
            int n=IsWindowEnabled(GetDlgItem(self.panel,DIFF_REVIEW))?5:4;
            group=(group+(GetKeyState(VK_SHIFT)<0?n-1:1))%n;
            SetFocus(GetDlgItem(self.panel,group==0?DIFF_SPACE:group==1?checked:group==2?DIFF_SYNTAX:group==3?DIFF_FIND:DIFF_REVIEW));
        } else if(arrow) {
            int next=id==DIFF_SPLIT?DIFF_UNIFIED:DIFF_SPLIT;
            SetFocus(GetDlgItem(self.panel,next));
            send(self.panel,next,BM_CLICK);
        } else if(!(l&(1L<<30)))send(self.panel,search?DIFF_FIND:id,BM_CLICK);
        return 0;
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<DiffPanel*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<DiffPanel*>(l);
            self->panel=h;SetWindowLongPtrW(h,DWLP_USER,l);
            SetWindowTextW(h,L"差异选项");styleDialog(h);
            for(int id:{DIFF_SPACE,DIFF_UNIFIED,DIFF_SPLIT,DIFF_SYNTAX,DIFF_FIND,DIFF_REVIEW})
                SetWindowSubclass(GetDlgItem(h,id),key,4,l);
            return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_NCDESTROY){self->panel=nullptr;self->anchor=nullptr;return FALSE;}
        if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT){self->paint(HDC(w));return TRUE;}
        if(msg==WM_DRAWITEM && (w==DIFF_FIND || w==DIFF_REVIEW)) {
            auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
            auto r=d.rcItem;
            fill(d.hDC,r,(d.itemState&ODS_SELECTED)?highlight:surface);
            r.left+=px(h,5);r.right-=px(h,5);
            label(d.hDC,r,text(h,int(w)),uiFonts(h).compactFont,(d.itemState&ODS_DISABLED)?muted:accent);
            label(d.hDC,r,w==DIFF_FIND?L"Ctrl+F":L"F7",uiFonts(h).compactFont,muted,DT_RIGHT);
            if(d.itemState&ODS_FOCUS)DrawFocusRect(d.hDC,&d.rcItem);
            return TRUE;
        }
        if(msg!=WM_COMMAND || HIWORD(w)!=BN_CLICKED)return FALSE;
        int id=LOWORD(w);
        if(id==IDCANCEL){self->close();return TRUE;}
        if(id==DIFF_FIND || id==DIFF_REVIEW)self->close(false);
        else if(id!=DIFF_SPACE && id!=DIFF_SYNTAX && id!=DIFF_SPLIT && id!=DIFF_UNIFIED)return FALSE;
        SendMessageW(GetParent(h),WM_COMMAND,id,0);
        return TRUE;
    }
    void toggle(HWND h,PatchView& owner,bool hide,bool editable) {
        if(open()){close();return;}
        anchor=GetDlgItem(h,DIFF_OPTIONS);
        if(!IsWindowEnabled(anchor) || !IsWindowVisible(anchor))return;
        if(!panel && !CreateDialogParamW(app,MAKEINTRESOURCEW(DIFF_PANEL),h,proc,(LPARAM)this))return;
        interactive=editable;view=&owner;
        auto u=[&](int n){return px(h,n);};
        RECT parent{},button{};GetClientRect(h,&parent);GetWindowRect(anchor,&button);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&button),2);
        int top=displayTop(),width=u(250),height=u(top+165);
        int x=std::max(0,int(button.right)-width);
        int y=std::min<int>(button.bottom+u(5),parent.bottom-height-u(4));
        auto place=[&](int id,int at) {
            send(panel,id,WM_SETFONT,(WPARAM)uiFonts(h).compactFont,FALSE);
            MoveWindow(GetDlgItem(panel,id),u(10),u(at),width-u(20),u(24),FALSE);
        };
        place(DIFF_SPACE,62);place(DIFF_UNIFIED,top+21);place(DIFF_SPLIT,top+46);
        place(DIFF_SYNTAX,top+71);place(DIFF_FIND,top+108);
        place(DIFF_REVIEW,top+134);
        sync(owner.split(),hide,owner.highlightCode);
        SetPropW(anchor,L"MyGitHub.DiffPanel",panel);
        SetWindowPos(panel,HWND_TOP,x,std::max(0,y),width,height,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        SetFocus(GetDlgItem(panel,DIFF_SPACE));
        RedrawWindow(panel,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
} diffPanel;
