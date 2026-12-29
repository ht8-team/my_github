struct RebaseDriver {
    int step;
    bool cancel;
    ULONGLONG deadline=GetTickCount64()+18000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<RebaseDriver*>(GetPropW(owner,L"RebaseDriver"));
        if(!self)return;
        if(GetTickCount64()>self->deadline){std::cerr<<"Rebase UI timeout at "<<self->step<<std::endl;std::exit(350);}
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowEnabled(dlg) || !IsWindowVisible(dlg))return;
        if(self->step==-2 && GetDlgItem(dlg,PICKER_LIST)) {
            RECT area{};GetClientRect(GetDlgItem(dlg,PICKER_LIST),&area);
            int count=int(send(dlg,PICKER_LIST,LB_GETCOUNT));
            if(text(dlg,HEADING)!=L"为 main 选择新基底" || count!=3 ||
               area.bottom!=count*send(dlg,PICKER_LIST,LB_GETITEMHEIGHT))std::exit(351);
            set(dlg,QUERY,L"integration");++self->step;
        } else if(self->step==-1 && GetDlgItem(dlg,PICKER_LIST) && IsWindowEnabled(GetDlgItem(dlg,IDOK))) {
            if(text(dlg,IDOK)!=L"处理冲突…" || !text(dlg,INFO).starts_with(L"将在新基底上重放 2") ||
               !snapshot(dlg,L"rebase-source"))std::exit(352);
            ++self->step;send(dlg,IDOK,BM_CLICK);
        } else if((self->step==0 || self->step==5 || self->step==6) && GetDlgItem(dlg,CONFLICT_EDITOR)) {
            auto file=text(dlg,HEADING);
            if(file==L"first.txt" || file==L"details.txt") {
                if(self->step==6 || !text(dlg,ROUTE_TITLE).starts_with(file==L"first.txt"?L"变基 1 / 2":L"变基 2 / 2"))
                    std::exit(353);
                send(dlg,CHOOSE_THEIRS,BM_CLICK);return;
            }
            if(file!=L"layout.txt" || !IsWindowVisible(GetDlgItem(dlg,REBASE_PAUSE)) ||
               !IsWindowEnabled(GetDlgItem(dlg,REBASE_PAUSE)))std::exit(353);
            std::wstring contents;
            if(!text(dlg,ROUTE_TITLE).starts_with(L"变基 2 / 2") ||
               text(dlg,CHOOSE_OURS)!=L"使用新基底版本" || text(dlg,CHOOSE_THEIRS)!=L"使用重放版本" ||
               !conflictText(dlg,contents))std::exit(353);
            if(self->step==6) {
                CHARRANGE selection{};
                send(dlg,CONFLICT_EDITOR,EM_EXGETSEL,0,(LPARAM)&selection);
                if(contents!=L"保留这段编辑\r下一步再处理\r" || selection.cpMin!=2 || selection.cpMax!=5 ||
                   !text(dlg,INFO).starts_with(L"已恢复") || !snapshot(dlg,L"rebase-resume"))std::exit(353);
                send(dlg,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)L"新编辑");
                send(dlg,CONFLICT_EDITOR,EM_SETSEL,1,3);
                inspectQueue(dlg,false);
                send(dlg,CONFLICT_EDITOR,EM_EXGETSEL,0,(LPARAM)&selection);
                if(selection.cpMin!=1 || selection.cpMax!=3 || GetFocus()!=GetDlgItem(dlg,CONFLICT_EDITOR))std::exit(353);
                send(dlg,CONFLICT_TOGGLE,BM_CLICK);
                std::wstring original;
                if(!IsWindowVisible(GetDlgItem(dlg,CONFLICT_ORIGINAL)) || IsWindowVisible(GetDlgItem(dlg,CONFLICT_EDITOR)) ||
                   !(GetWindowLongPtrW(GetDlgItem(dlg,CONFLICT_ORIGINAL),GWL_STYLE)&ES_READONLY) ||
                   !conflictText(dlg,original,CONFLICT_ORIGINAL) || original.find(L"upstream")==original.npos ||
                   original.find(L"local")==original.npos || !snapshot(dlg,L"rebase-original"))std::exit(353);
                for(int id:{CHOOSE_OURS,CHOOSE_THEIRS,IDOK,REBASE_PAUSE})
                    if(IsWindowEnabled(GetDlgItem(dlg,id)))std::exit(353);
                if(self->cancel)SendMessageW(dlg,WM_COMMAND,IDCANCEL,0);
                else send(dlg,CONFLICT_TOGGLE,BM_CLICK);
                send(dlg,CONFLICT_EDITOR,EM_EXGETSEL,0,(LPARAM)&selection);
                std::wstring edited;
                if(!IsWindowVisible(GetDlgItem(dlg,CONFLICT_EDITOR)) || selection.cpMin!=1 || selection.cpMax!=3 ||
                   !conflictText(dlg,edited) || edited.find(L"新编辑")==edited.npos ||
                   !send(dlg,CONFLICT_EDITOR,EM_UNDO) || !conflictText(dlg,edited) || edited!=contents)std::exit(353);
            } else if(contents.find(L"upstream")==std::wstring::npos || contents.find(L"local")==std::wstring::npos ||
                      !snapshot(dlg,L"rebase-conflict"))std::exit(353);
            if(self->step==5) {
                send(dlg,CONFLICT_EDITOR,EM_SETSEL,0,-1);
                send(dlg,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)L"保留这段编辑\r下一步再处理\r");
                send(dlg,CONFLICT_EDITOR,EM_SETSEL,2,5);
                self->step=2;send(dlg,REBASE_PAUSE,BM_CLICK);return;
            }
            send(dlg,CONFLICT_EDITOR,EM_SETSEL,0,-1);
            send(dlg,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)L"combined\r");
            self->step=1;send(dlg,IDOK,BM_CLICK);
        } else if(self->step==1 && GetDlgItem(dlg,SERIES_LIST)) {
            if(send(dlg,SERIES_LIST,LB_GETCOUNT)!=2 || text(dlg,IDOK)!=L"确认变基" ||
               !text(dlg,HEADING).starts_with(L"将 main 变基到 ") || !text(dlg,MERGE_NOTE).starts_with(L"从旧到新重放 2"))
                std::exit(354);
            set(dlg,AUTHOR_NAME,L"Review Fixture");set(dlg,AUTHOR_EMAIL,L"review@example.invalid");
            if(!snapshot(dlg,L"rebase-confirm"))std::exit(355);
            ++self->step;send(dlg,self->cancel?IDCANCEL:IDOK,BM_CLICK);
        } else if((self->step==3 || self->step==4) && GetDlgItem(dlg,RESET_RANGE)) {
            bool fast=self->step==3;
            if(GetFocus()!=GetDlgItem(dlg,IDCANCEL) || text(dlg,IDOK)!=(fast?L"确认快进":L"撤销变基") ||
               !snapshot(dlg,fast?L"rebase-fast-forward":L"rebase-undo"))std::exit(356);
            self->step=2;send(dlg,self->cancel?IDCANCEL:IDOK,BM_CLICK);
        }
    }
};
bool rebaseWindows(HWND h,bool night,const auto& settle,int phase=0) {
    struct OriginalSettings {
        std::filesystem::path original=fixtureSettings;
        ~OriginalSettings(){fixtureSettings=original;}
    } restore;
    fixtureSettings=std::filesystem::absolute(night?L"rebase-settings-dark":L"rebase-settings-light");
    auto fail=[&](int line) {
        std::cerr<<"Rebase failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<std::endl;return false;
    };
    desktop.open(h,night?"rebase-dark":"rebase-light");
    if(!settle() || localLog || !rows.empty())return fail(__LINE__);
    auto original=desktop.version;
    auto run=[&](int step,bool cancel,int command) {
        RebaseDriver driver{step,cancel};
        if(!SetPropW(h,L"RebaseDriver",&driver) || !SetTimer(h,96,40,RebaseDriver::tick))return false;
        SendMessageW(h,WM_COMMAND,command,0);
        bool done=settle();
        KillTimer(h,96);RemovePropW(h,L"RebaseDriver");
        return done && driver.step==2;
    };
    auto key=rebaseDraft::scope(desktop.path,original);
    if(phase!=1) {
        if(!desktop.hasPausedRebase() || !IsWindowVisible(GetDlgItem(h,EMPTY_ACTION)) ||
           text(h,EMPTY_ACTION)!=L"继续变基…" || recentOwner()!="101")return fail(__LINE__);
        auto stored=rebaseDraft::read(key);
        if(stored.at("answers").size()!=1 || stored.at("resolutions").size()!=1 ||
           stored.contains("confirmed") || stored.contains("author") || stored.contains("token"))return fail(__LINE__);
        for(auto field:{"owner","root","branch"}) {
            auto another=key;another[field]="different";
            if(!rebaseDraft::read(another).is_null())return fail(__LINE__);
        }
        auto menu=menuEntries(h,MENU_BRANCH);
        for(int cmd:{REBASE_RESUME,REBASE_FORGET})
            if(std::none_of(menu.begin(),menu.end(),[&](const auto& e){return e.command==cmd && e.enabled;}))return fail(__LINE__);
        if(phase==2) {
            send(h,EMPTY_ACTION,BM_CLICK);
            return (settle() && text(h,STATUS).find(L"变基目标已更新")!=std::wstring::npos &&
                    desktop.version==original && rebaseDraft::read(key)==stored) || fail(__LINE__);
        }
        if(!snapshot(h,L"rebase-paused") || !run(6,true,REBASE_RESUME) || !desktop.hasPausedRebase() ||
           rebaseDraft::read(key)!=stored || desktop.version!=original)return fail(__LINE__);
        if(!run(6,false,EMPTY_ACTION) || desktop.hasPausedRebase() || !rebaseDraft::read(key).is_null())return fail(__LINE__);
    } else {
        BYTE saved[256]{},keys[256]{};
        keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
        if(!GetKeyboardState(saved) || !SetKeyboardState(keys))return fail(__LINE__);
        send(h,ITEMS,WM_KEYDOWN,'E');
        if(!SetKeyboardState(saved))return fail(__LINE__);
        MSG msg{};
        if(!PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) || LOWORD(msg.wParam)!=BRANCH_REBASE)return fail(__LINE__);
        if(!run(-2,true,BRANCH_REBASE) || desktop.version!=original || desktop.canUndoRebase())return fail(__LINE__);
        desktop.compareHistory(h,"future",true,false);
        if(!settle() || !localView.mergeOffer() || !run(3,true,COMPARE_REBASE) || desktop.version!=original)return fail(__LINE__);
        desktop.compareHistory(h,"origin/integration",true,true);
        if(!settle() || !localView.mergeOffer() || !run(5,false,COMPARE_REBASE) || !desktop.hasPausedRebase() ||
           desktop.version!=original || desktop.canUndoRebase())return fail(__LINE__);
        auto stored=rebaseDraft::read(key);
        try {rebaseDraft::update(key,"outdated",nullptr);return fail(__LINE__);}catch(const std::runtime_error&) {}
        std::ifstream file(rebaseDraft::folder(key)/L"0.dpapi",std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(file)),{});
        return (!bytes.empty() && bytes.find("保留这段编辑")==std::string::npos && rebaseDraft::read(key)==stored) || fail(__LINE__);
    }
    if(!localLog ||
       !desktop.canUndoRebase() || localView.comparing() || rows.size()!=4 || rows.at(0).at("author")!="Bob" ||
       rows.at(1).at("author")!="Alice" || rows.at(2).at("sha")!=desktop.branchTips.at("integration") ||
       !snapshot(h,L"rebase-result"))return fail(__LINE__);
    auto menu=commitMenu(0);
    bool available=GetMenuState(menu,UNDO_REBASE,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(menu,LOG_UNDO_REWRITE,MF_BYCOMMAND)==UINT(-1);
    DestroyMenu(menu);
    if(!available || !run(4,true,UNDO_REBASE) || !desktop.canUndoRebase() || !run(4,false,UNDO_REBASE) ||
       desktop.canUndoRebase() || desktop.version.at("head")!=original.at("head") || rows.size()!=3)return fail(__LINE__);
    return true;
}
