struct RebaseDriver {
    int step;
    bool cancel;
    ULONGLONG deadline=GetTickCount64()+18000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<RebaseDriver*>(GetPropW(owner,L"RebaseDriver"));
        if(!self)return;
        if(GetTickCount64()>self->deadline){std::cerr<<"Rebase UI timeout at "<<self->step<<std::endl;std::exit(350);}
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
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
        } else if(self->step==0 && GetDlgItem(dlg,CONFLICT_EDITOR)) {
            std::wstring contents;
            if(!text(dlg,ROUTE_TITLE).starts_with(L"变基 2 / 2") ||
               text(dlg,CHOOSE_OURS)!=L"使用新基底版本" || text(dlg,CHOOSE_THEIRS)!=L"使用重放版本" ||
               !conflictText(dlg,contents) || contents.find(L"upstream")==std::wstring::npos ||
               contents.find(L"local")==std::wstring::npos || !snapshot(dlg,L"rebase-conflict"))std::exit(353);
            send(dlg,CONFLICT_EDITOR,EM_SETSEL,0,-1);
            send(dlg,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)L"combined\r");
            ++self->step;send(dlg,IDOK,BM_CLICK);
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
bool rebaseWindows(HWND h,bool night,const auto& settle) {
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
    if(!settle() || !localView.mergeOffer() || !run(0,false,COMPARE_REBASE) || !localLog ||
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
