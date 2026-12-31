// Use the actual history controls and the real second page of long-history.
struct CommitJumpDriver {
    enum Action { Cancel,Locate,Compare,Stale } action;
    bool done=false,requested=false;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void check(bool ok,int line) {
        if(!ok) {
            std::cerr<<"Commit jump failed at "<<line<<", rows="<<rows.size()
                     <<", cursor="<<desktop.cursor<<", focus="<<GetDlgCtrlID(GetFocus())<<std::endl;
            std::exit(456);
        }
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CommitJumpDriver*>(GetPropW(owner,L"CommitJumpTest"));
        if(!self || self->done)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,RANGE_COUNT))return;
        auto& picker=*reinterpret_cast<CommitJump*>(GetWindowLongPtrW(h,DWLP_USER));
        if(self->requested && picker.entries.size()==100)return;
        self->done=true;
        if(!self->requested) {
            check(GetFocus()==GetDlgItem(h,QUERY) && picker.selectedIndex(h)==send(owner,ITEMS,LB_GETCURSEL)
                && picker.entries.size()==rows.size() && picker.hits.size()==rows.size(),__LINE__);
            if(self->action==Cancel) {
                set(h,QUERY,L"  REVISION 10 ");
                check(picker.hits.size()==11 && picker.selectedIndex(h)==195,__LINE__);
                send(h,QUERY,WM_KEYDOWN,VK_DOWN);
                check(picker.selectedIndex(h)==96 && snapshot(h,L"commit-jump"),__LINE__);
                send(h,QUERY,WM_KEYDOWN,VK_UP);check(picker.selectedIndex(h)==195,__LINE__);
                set(h,QUERY,L"lin chen");check(picker.hits.size()==205,__LINE__);
                set(h,QUERY,L"FIXTURE@example.invalid");check(picker.hits.size()==205,__LINE__);
                set(h,QUERY,picker.entries[105].sha.substr(0,12));
                check(picker.hits.size()==1 && picker.selectedIndex(h)==105,__LINE__);
                set(h,QUERY,L"unmatched-commit");
                check(!IsWindowEnabled(GetDlgItem(h,IDOK)) && !IsWindowEnabled(GetDlgItem(h,RANGE_COPY))
                    && IsWindowVisible(GetDlgItem(h,OPT_EMPTY)) && !IsWindowVisible(GetDlgItem(h,RANGE_MORE)),__LINE__);
                SendMessageW(h,WM_COMMAND,IDOK,0);check(IsWindow(h),__LINE__);
                send(h,IDCANCEL,BM_CLICK);return;
            }
            set(h,QUERY,L"PAGE-two");
            if(self->action==Compare) {
                check(picker.hits.empty() && IsWindowEnabled(GetDlgItem(h,RANGE_MORE)) &&
                    text(h,HEADING).find(L"base")!=std::wstring::npos && snapshot(h,L"commit-jump-empty"),__LINE__);
                send(h,RANGE_MORE,BM_CLICK);
                self->requested=true;self->done=false;return;
            }
        }
        check(picker.hits.size()==1 && picker.selectedIndex(h)==105 && text(h,QUERY)==L"PAGE-two" &&
              picker.entries.at(105).title==L"Revision 100" && !IsWindowVisible(GetDlgItem(h,RANGE_MORE)),__LINE__);
        if(self->action==Stale) {
            picker.compareHead="obsolete";send(h,IDOK,BM_CLICK);return;
        }
        check(snapshot(h,self->requested?L"commit-jump-compare":L"commit-jump-tag"),__LINE__);
        SetFocus(GetDlgItem(h,ITEMS));
        check(historyKey(h,VK_CONTROL,'C') && OpenClipboard(h),__LINE__);
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto value=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool copied=value && wide(rows.at(105).value("sha",""))==value;
        if(value)GlobalUnlock(data);
        CloseClipboard();check(copied,__LINE__);
        send(h,ITEMS,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(12,29000));
        check(IsWindowVisible(h),__LINE__);
        if(self->requested)send(h,IDOK,BM_CLICK);
        else send(h,ITEMS,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(12,12));
    }
    void run(HWND h,const auto& wait) {
        auto selection=localView.commits.rows;
        auto query=localView.historyRequest();
        auto sha=localView.summary.sha;
        int prior=desktop.cursor,file=desktop.fileIndex;
        SetFocus(GetDlgItem(h,ITEMS));
        check(IsWindowEnabled(GetDlgItem(h,LOG_JUMP)) && IsWindowVisible(GetDlgItem(h,LOG_JUMP)),__LINE__);
        check(SetPropW(h,L"CommitJumpTest",this) && SetTimer(h,278,40,tick),__LINE__);
        if(action==Cancel) {
            BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
            check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
            check((send(h,ITEMS,WM_GETDLGCODE,'J')&DLGC_WANTMESSAGE)!=0,__LINE__);
            send(h,ITEMS,WM_KEYDOWN,'J');check(SetKeyboardState(saved)!=FALSE,__LINE__);
        } else if(action==Locate) {
            // Opening View from the keyboard selects its first enabled command.
            SendMessageW(h,WM_COMMAND,MENU_VIEW,0);
            check(menuPane.current()>=0 && menuPane.entries.at(menuPane.current()).command==LOG_JUMP &&
                menuPane.entries.at(menuPane.current()).shortcut==L"Ctrl+J",__LINE__);
            send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
        } else send(h,LOG_JUMP,BM_CLICK);
        KillTimer(h,278);RemovePropW(h,L"CommitJumpTest");
        check(done && localView.historyRequest()==query,__LINE__);
        if(action==Cancel || action==Stale) {
            check(!desktop.task.valid() && prior==desktop.cursor && file==desktop.fileIndex &&
                localView.commits.rows==selection && sha==localView.summary.sha,__LINE__);
        } else {
            check(wait() && !localView.commits.multiple() && desktop.cursor==105 &&
                localView.summary.sha==rows.at(105).value("sha","") && localView.files.size()==2,__LINE__);
            RECT area{},target{};GetClientRect(GetDlgItem(h,ITEMS),&area);
            check(send(h,ITEMS,LB_GETITEMRECT,105,(LPARAM)&target)!=LB_ERR &&
                target.top>0 && target.bottom<area.bottom,__LINE__);
            check(snapshot(h,action==Compare?L"commit-jump-ahead":L"commit-jump-selected"),__LINE__);
            desktop.selectCommits(h,0,{},0);check(wait(),__LINE__);
        }
        std::cout<<"PASS commit jump action="<<action<<", loaded="<<rows.size()<<std::endl;
    }
};
