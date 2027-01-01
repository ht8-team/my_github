// A stash restore is always read-only here. Only a checkout can offer a
// one-time switch to "leave changes on the source branch".
struct BlockedFilesDialog {
    const Json& result;
    const Json* checkout=nullptr;
    bool canRetry=false;
    std::wstring description;

    void copy(HWND h) const {
        size_t row=size_t(send(h,SWITCH_BLOCKED_FILES,LB_GETCURSEL));
        const auto& paths=result.at("blockedFiles");
        if(row>=paths.size())return;
        bool copied=Reader::copyUnicode(h,wide(paths.at(row).get<std::string>()));
        set(h,ROUTE_TITLE,copied?L"已复制完整相对路径":L"暂时无法复制路径，请重试。");
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        const auto& paths=result.at("blockedFiles");
        if(d.itemID>=paths.size())return;
        auto r=d.rcItem;auto dc=d.hDC;
        auto u=[&](int n){return px(h,n);};
        bool selected=d.itemState&ODS_SELECTED;
        bool focused=selected && GetFocus()==d.hwndItem;
        fill(dc,r,focused?blue:selected?highlight:surface);
        glyph(dc,CONFLICT_NOTICE,u(13),(r.top+r.bottom-u(15))/2,u(15),
              focused?white:dark?RGB(227,179,65):RGB(154,103,0));
        pathLabel(dc,{u(38),r.top,r.right-u(16),r.bottom},wide(paths.at(d.itemID).get<std::string>()),
                  focused?white:ink,focused?white:muted,uiFonts(h).compactFont);
        if(!focused)fill(dc,{u(38),r.bottom-1,r.right,r.bottom},border());
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_MEASUREITEM && w==SWITCH_BLOCKED_FILES) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,34);return TRUE;
        }
        auto self=reinterpret_cast<BlockedFilesDialog*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<BlockedFilesDialog*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            const auto& paths=self->result.at("blockedFiles");
            fitDialogRows(h,SWITCH_BLOCKED_FILES,paths.size());styleDialog(h);
            const auto& fonts=uiFonts(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)fonts.heading,TRUE);
            send(h,INFO,WM_SETFONT,(WPARAM)fonts.compactFont,TRUE);
            bool restore=!self->checkout;
            auto target=wide(restore?self->result.value("stash",""):self->checkout->value("target",""));
            bool commit=!restore && self->checkout->value("op","")=="checkoutCommit";
            if(commit || restore)target=target.substr(0,8);
            if(restore)SetWindowTextW(h,L"无法恢复搁置");
            std::wstring prefix=restore?L"无法恢复搁置  ":commit?L"无法检出提交  ":L"无法切换到  ";
            RECT bounds{};GetClientRect(GetDlgItem(h,HEADING),&bounds);
            auto dc=GetDC(h);auto old=SelectObject(dc,fonts.heading);
            auto shown=fitBranchLabel(dc,target,bounds.right-MatchLabel::width(dc,prefix)-px(h,4));
            SelectObject(dc,old);ReleaseDC(h,dc);
            set(h,HEADING,prefix+shown);
            if(shown!=target)SetWindowTextW(h,(prefix+target).c_str());
            self->description=self->result.value("truncated",false)?L"受阻文件较多，仅显示部分路径。":
                restore?L"以下 "+displayCount(paths.size())+L" 个文件阻止了恢复。":
                        L"继续切换会覆盖以下 "+displayCount(paths.size())+L" 个本地文件。";
            set(h,ROUTE_TITLE,self->description);
            if(!restore && self->canRetry) {
                auto count=self->result.at("stashRetry").value("count",0);
                set(h,INFO,L"将在原分支搁置全部 "+displayCount(count)+L" 个更改文件，包含未跟踪文件。\r\n切回原分支后，按 Ctrl+H 查看并恢复。");
            } else {
                ShowWindow(GetDlgItem(h,IDOK),SW_HIDE);
                set(h,IDCANCEL,L"关闭");
                set(h,INFO,self->result.contains("stashRetry")?L"无法核对当前工作树。请手动保存更改后再试。":
                    wide(self->result.value("error","请先保存本地更改。")));
            }
            for(const auto& path:paths) {
                auto name=wide(path.get<std::string>());
                if(send(h,SWITCH_BLOCKED_FILES,LB_ADDSTRING,0,(LPARAM)name.c_str())<0){EndDialog(h,IDCANCEL);return TRUE;}
            }
            send(h,SWITCH_BLOCKED_FILES,LB_SETCURSEL,0);
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=SWITCH_BLOCKED_FILES)return repositoryDivider(w,l);
            self->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg==WM_VKEYTOITEM) {
            bool copy=LOWORD(w)=='C' && GetKeyState(VK_CONTROL)<0;
            if(copy)self->copy(h);
            SetWindowLongPtrW(h,DWLP_MSGRESULT,copy?-2:-1);return TRUE;
        }
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg!=WM_COMMAND)return FALSE;
        switch(LOWORD(w)) {
            case SWITCH_BLOCKED_FILES:
                if(HIWORD(w)==LBN_SELCHANGE)set(h,ROUTE_TITLE,self->description);
                return TRUE;
            case FILE_COPY_RELATIVE:self->copy(h);return TRUE;
            case IDOK:if(self->checkout && self->canRetry)EndDialog(h,IDOK);return TRUE;
            case IDCANCEL:EndDialog(h,IDCANCEL);return TRUE;
        }
        return FALSE;
    }
};
