struct ReorderDriver {
    bool keyboard=false,undo=false,seen=false;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<ReorderDriver*>(GetPropW(owner,L"ReorderDriver"));
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!self || self->seen || !dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(self->undo) {
            if(text(dlg,IDOK)!=L"撤销重排" || !snapshot(dlg,L"reorder-undo"))std::exit(338);
        } else {
            if(text(dlg,IDOK)!=L"确认重排" || send(dlg,SERIES_LIST,LB_GETCOUNT)!=(self->keyboard?2:3) ||
               send(dlg,SERIES_LIST,LB_GETCURSEL)!=1)std::exit(339);
            auto checkRow=[&](int index,const wchar_t* prefix) {
                auto len=send(dlg,SERIES_LIST,LB_GETTEXTLEN,index);
                if(len<0 || len>1000)std::exit(340);
                std::wstring line(size_t(len)+1,0);
                send(dlg,SERIES_LIST,LB_GETTEXT,index,(LPARAM)line.data());
                if(!line.starts_with(prefix))std::exit(341);
            };
            checkRow(0,L"实验功能");checkRow(1,L"调整历史记录布局");
            if(!self->keyboard)checkRow(2,L"增加历史记录");
            set(dlg,AUTHOR_NAME,L"Review Fixture");set(dlg,AUTHOR_EMAIL,L"review@example.invalid");
            if(!snapshot(dlg,self->keyboard?L"reorder-single":L"reorder-group"))std::exit(342);
        }
        self->seen=true;
        send(dlg,self->keyboard?IDCANCEL:IDOK,BM_CLICK);
    }
};
bool reorderWindows(HWND h,const auto& settle) {
    auto fail=[&](int line) {
        std::cerr<<"Reorder failed at "<<line<<" mode "<<int(historyDrag.mode)<<" slot "<<historyDrag.slot
            <<" target "<<historyDrag.target<<" status "<<toUtf8(text(h,STATUS))<<std::endl;return false;
    };
    auto item=GetDlgItem(h,ITEMS);
    if(!localLog || rows.size()!=4 || desktop.cursor!=0)return fail(__LINE__);
    auto original=desktop.version;
    auto point=[&](int row,bool edge=false) {
        RECT r{};
        if(send(h,ITEMS,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR)std::exit(343);
        return MAKELPARAM(px(h,55),edge?r.bottom-2:(r.top+r.bottom)/2);
    };
    auto invoke=[&](bool keyboard,bool undo,auto action) {
        ReorderDriver driver{keyboard,undo};
        if(!SetPropW(h,L"ReorderDriver",&driver) || !SetTimer(h,94,40,ReorderDriver::tick))return false;
        action();
        bool done=settle();
        KillTimer(h,94);RemovePropW(h,L"ReorderDriver");
        return done && driver.seen && localLog;
    };
    auto menu=commitMenu(0);
    bool enabled=GetMenuState(menu,LOG_REORDER,MF_BYCOMMAND)==MF_ENABLED;
    DestroyMenu(menu);
    if(!enabled)return fail(__LINE__);
    SendMessageW(h,WM_COMMAND,LOG_REORDER,0);
    send(h,ITEMS,WM_KEYDOWN,VK_DOWN);
    if(historyDrag.slot!=2 || !snapshot(h,L"reorder-keyboard"))return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    if(historyDrag.active() || desktop.version!=original)return fail(__LINE__);
    SendMessageW(h,WM_COMMAND,LOG_REORDER,0);
    send(h,ITEMS,WM_KEYDOWN,VK_DOWN);
    if(!invoke(true,false,[&]{send(h,ITEMS,WM_KEYDOWN,VK_RETURN);}) || desktop.version!=original)return fail(__LINE__);
    // A drop onto a commit opens the squash dialog. Cancel to verify the
    // source and target were combined only in the temporary request.
    send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON,point(2));
    send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(0));
    if(GetCapture()!=item || historyDrag.target!=0 || !snapshot(h,L"drag-squash"))return fail(__LINE__);
    SquashDriver squash{false,true};
    if(!SetPropW(h,L"SquashDriver",&squash) || !SetTimer(h,93,40,SquashDriver::tick))return fail(__LINE__);
    send(h,ITEMS,WM_LBUTTONUP,0,point(0));
    bool done=settle();
    KillTimer(h,93);RemovePropW(h,L"SquashDriver");
    if(!done || !squash.seen || GetCapture()==item || desktop.version!=original)return fail(__LINE__);
    // Lost capture and out-of-bounds drops must not perform an operation.
    for(bool lost:{true,false}) {
        send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON,point(0));
        send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(1,true));
        if(historyDrag.slot!=2)return fail(__LINE__);
        if(lost)ReleaseCapture();
        else send(h,ITEMS,WM_LBUTTONUP,0,MAKELPARAM(-5,-5));
        if(historyDrag.active() || GetCapture()==item || desktop.task.valid())return fail(__LINE__);
    }
    if(!historyClick(h,2,MK_CONTROL) || !settle() || localView.commits.rows!=std::set<int>{0,2})return fail(__LINE__);
    send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON,point(0));
    send(h,ITEMS,WM_MOUSEMOVE,MK_LBUTTON,point(1,true));
    if(historyDrag.slot!=2 || historyDrag.source.size()!=2 || !snapshot(h,L"drag-reorder"))return fail(__LINE__);
    if(!invoke(false,false,[&]{send(h,ITEMS,WM_LBUTTONUP,0,point(1,true));}) || rows.size()!=4 ||
       rows.at(0).at("title")!="实验功能" || rows.at(1).at("author")!="Bob" || rows.at(2).at("author")!="Alice" ||
       !desktop.rewriteReceipt.value("reorder",false) || !historyBanner(h,L"重排") ||
       !snapshot(h,L"reorder-result") || !snapshot(h,L"rewrite-success"))return fail(__LINE__);
    auto undoMenu=commitMenu(0);
    bool canUndo=GetMenuState(undoMenu,LOG_UNDO_REWRITE,MF_BYCOMMAND)==MF_ENABLED;
    DestroyMenu(undoMenu);
    if(!canUndo || !invoke(false,true,[&]{send(h,HISTORY_UNDO,BM_CLICK);}) ||
       desktop.version!=original || desktop.rewriteReceipt.is_object() || !historyBanner(h,L"重排",false))return fail(__LINE__);
    return true;
}
