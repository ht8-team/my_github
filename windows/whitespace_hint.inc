// The filtered patch has no selectable keys. Offer a fresh preview and retain
// only a navigation target, never a queued checkbox or index operation.
struct WhitespaceHint {
    HWND panel=nullptr;
    unsigned long long stamp=0,expected=0;
    int key=0;
    std::wstring value;
    bool open() const {return panel && IsWindowVisible(panel);}
    void close(bool focus=false) {
        if(!open())return;
        auto h=GetParent(panel);
        ShowWindow(panel,SW_HIDE);
        if(focus && IsWindowVisible(GetDlgItem(h,PATCH_VIEW)))SetFocus(GetDlgItem(h,PATCH_VIEW));
    }
    void restore(HWND h) {
        if(!expected)return;
        auto wanted=std::exchange(expected,0ULL);
        auto& view=patchView;
        if(wanted!=view.revision || localLog || localView.stash || localView.ignoreWhitespace())return;
        for(int i=0;i<int(view.lines.size());++i) {
            const auto& line=view.lines[i];
            if(line.key!=key || line.value!=value)continue;
            int row=view.rowOf[i];
            view.side(view.split() && key>0);
            send(h,PATCH_VIEW,LB_SETCURSEL,row);
            RECT area{};GetClientRect(GetDlgItem(h,PATCH_VIEW),&area);
            int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
            send(h,PATCH_VIEW,LB_SETTOPINDEX,std::max(0,row-int(area.bottom)/height/3));
            InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
            break;
        }
        value.clear();
    }
    static LRESULT CALLBACK input(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto& self=*reinterpret_cast<WhitespaceHint*>(data);
        if(msg==WM_KILLFOCUS && !IsChild(self.panel,HWND(w)))self.close();
        if((msg==WM_KEYDOWN || msg==WM_GETDLGCODE) && (w==VK_ESCAPE || w==VK_RETURN || w==VK_TAB)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(w==VK_ESCAPE)self.close(true);
            else if(w==VK_TAB)SetFocus(GetDlgItem(self.panel,GetDlgCtrlID(item)==IDOK?IDCANCEL:IDOK));
            else if(!(l&(1L<<30)))SendMessageW(item,BM_CLICK,0,0);
            return 0;
        }
        return DefSubclassProc(item,msg,w,l);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<WhitespaceHint*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<WhitespaceHint*>(l);
            self->panel=h;SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);SetWindowTextW(h,L"显示空白变更");
            for(int id:{IDOK,IDCANCEL})SetWindowSubclass(GetDlgItem(h,id),input,1,l);
            return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_NCDESTROY){self->panel=nullptr;return FALSE;}
        if(msg==WM_ERASEBKGND || msg==WM_PRINTCLIENT) {
            RECT r{};GetClientRect(h,&r);
            fill(HDC(w),r,border());InflateRect(&r,-1,-1);fill(HDC(w),r,surface);
            return TRUE;
        }
        if(msg!=WM_COMMAND || HIWORD(w)!=BN_CLICKED || !self->open())return FALSE;
        auto owner=GetParent(h);
        bool reveal=LOWORD(w)==IDOK && self->stamp==patchView.revision && localView.ignoreWhitespace() &&
            IsWindowVisible(GetDlgItem(owner,DIFF_REVEAL)) && IsWindowEnabled(GetDlgItem(owner,DIFF_REVEAL));
        self->close(true);
        if(reveal) {
            // preview() clears the old list once before installing the new patch.
            SendMessageW(owner,WM_COMMAND,DIFF_REVEAL,0);
            if(patchView.revision==self->stamp+1 && !localView.ignoreWhitespace())
                self->expected=patchView.revision+1;
        }
        return TRUE;
    }
    void show(HWND owner,int row,int index,bool right) {
        if(!panel && !CreateDialogParamW(app,MAKEINTRESOURCEW(WHITESPACE_HINT),owner,proc,(LPARAM)this))return;
        auto& line=patchView.lines[index];
        stamp=patchView.revision;expected=0;
        key=line.kind==L'+'?line.newLine:-line.oldLine;
        value=line.value;
        auto list=GetDlgItem(owner,PATCH_VIEW);
        RECT r{},parent{};
        if(send(owner,PATCH_VIEW,LB_GETITEMRECT,row,LPARAM(&r))==LB_ERR)return;
        MapWindowPoints(list,owner,reinterpret_cast<POINT*>(&r),2);GetClientRect(owner,&parent);
        POINT p{right?patchView.width(owner)/2:0,0};MapWindowPoints(list,owner,&p,1);
        auto u=[&](int n){return px(owner,n);};
        int width=u(296),height=u(119);
        int x=std::clamp(int(p.x)+u(6),0,std::max(0,int(parent.right)-width-u(4)));
        int y=r.bottom+u(4);
        if(y+height>parent.bottom)y=std::max(0,int(r.top)-height-u(4));
        auto place=[&](int id,int x,int y,int w,int h,HFONT font) {
            send(panel,id,WM_SETFONT,(WPARAM)font,FALSE);
            MoveWindow(GetDlgItem(panel,id),u(x),u(y),u(w),u(h),FALSE);
        };
        place(HEADING,14,11,268,21,uiFonts(owner).bodyFont);place(INFO,14,37,268,37,uiFonts(owner).smallFont);
        place(IDCANCEL,105,80,66,27,uiFonts(owner).smallFont);place(IDOK,179,80,103,27,uiFonts(owner).smallFont);
        SetWindowPos(panel,HWND_TOP,x,y,width,height,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        SetFocus(GetDlgItem(panel,IDOK));
        RedrawWindow(panel,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
} whitespaceHint;
