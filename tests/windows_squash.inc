// Exercise the actual buttons and layout, not just an in-memory receipt.
bool historyBanner(HWND h,const wchar_t* label,bool undo=true) {
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    if(!historyNotice.visible() || !visible(HISTORY_NOTICE) || !visible(HISTORY_DISMISS) ||
       visible(HISTORY_UNDO)!=undo || text(h,HISTORY_NOTICE).find(label)==std::wstring::npos)return false;
    RECT action{},dismiss{},message{},toolbar{},tabs{},bounds{};
    GetClientRect(h,&bounds);MapWindowPoints(h,nullptr,reinterpret_cast<POINT*>(&bounds),2);
    if(!GetWindowRect(GetDlgItem(h,HISTORY_NOTICE),&message) || !GetWindowRect(GetDlgItem(h,HISTORY_DISMISS),&dismiss) ||
       !GetWindowRect(GetDlgItem(h,RELOAD),&toolbar) || !GetWindowRect(GetDlgItem(h,LOCAL_HISTORY),&tabs) ||
       IsRectEmpty(&message) || IsRectEmpty(&dismiss) || message.top!=toolbar.bottom || message.bottom>=tabs.top ||
       message.right>=dismiss.left || dismiss.right>bounds.right || dismiss.top<message.top || dismiss.bottom>message.bottom)return false;
    if(!undo)return text(h,HISTORY_NOTICE).starts_with(L"已撤销");
    auto button=GetDlgItem(h,HISTORY_UNDO);
    return IsWindowEnabled(button) && text(h,HISTORY_UNDO).starts_with(L"撤销") &&
        GetWindowRect(button,&action) && !IsRectEmpty(&action) && message.right<action.left &&
        action.right<dismiss.left && action.top>=message.top && action.bottom<=message.bottom;
}
struct SquashDriver {
    bool undo=false,cancel=false,seen=false;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<SquashDriver*>(GetPropW(owner,L"SquashDriver"));
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!self || self->seen || !dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(self->undo) {
            if(!GetDlgItem(dlg,RESET_RANGE) || text(dlg,IDOK)!=L"撤销压缩" || !snapshot(dlg,L"squash-undo"))std::exit(332);
        } else {
            if(text(dlg,SUBJECT_INPUT)!=L"调整历史记录布局" || text(dlg,IDOK)!=L"压缩 2 个提交" ||
               text(dlg,ROUTE_TITLE).find(L"另外保留 1 个提交")==std::wstring::npos ||
               text(dlg,BODY_INPUT).find(L"保留提交正文")==std::wstring::npos ||
               text(dlg,BODY_INPUT).find(L"Co-authored-by: Bob <bob@example.invalid>")==std::wstring::npos ||
               text(dlg,BODY_INPUT).find(L"实验功能")!=std::wstring::npos)std::exit(333);
            set(dlg,AUTHOR_NAME,L"Review Fixture");set(dlg,AUTHOR_EMAIL,L"review@example.invalid");
            set(dlg,SUBJECT_INPUT,L"更新历史记录布局");
            if(!snapshot(dlg,L"squash-confirm"))std::exit(334);
            set(dlg,SUBJECT_INPUT,L"  ");send(dlg,IDOK,BM_CLICK);
            if(!IsWindow(dlg) || !text(dlg,INFO).starts_with(L"请填写"))std::exit(335);
            set(dlg,SUBJECT_INPUT,L"更新历史记录布局");
        }
        self->seen=true;
        send(dlg,self->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
bool squashWindows(HWND h,const auto& settle) {
    auto fail=[&](int line) {
        std::cerr<<"Squash window check failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<std::endl;return false;
    };
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || !localLog || rows.size()!=4 || !historyClick(h,2,MK_CONTROL) || !settle())return fail(__LINE__);
    auto original=desktop.version;
    auto invoke=[&](bool undo,bool cancel) {
        int command=undo?LOG_UNDO_REWRITE:LOG_SQUASH;
        auto menu=commitMenu(0);
        bool available=GetMenuState(menu,command,MF_BYCOMMAND)==MF_ENABLED;
        DestroyMenu(menu);
        if(!available)return false;
        SquashDriver driver{undo,cancel};
        if(!SetPropW(h,L"SquashDriver",&driver) || !SetTimer(h,93,40,SquashDriver::tick))return false;
        if(!undo)desktop.squashAnchor=rows.front().value("sha","");
        SendMessageW(h,WM_COMMAND,command,0);
        bool done=settle();
        KillTimer(h,93);RemovePropW(h,L"SquashDriver");
        return done && driver.seen && localLog;
    };
    if(!invoke(false,true) || desktop.version!=original || !localView.commits.multiple())return fail(__LINE__);
    if(!invoke(false,false) || rows.size()!=3 || rows.front().at("title")!="更新历史记录布局" ||
       rows.front().at("author")!="Alice" || rows.at(1).at("title")!="实验功能" ||
       !desktop.rewriteReceipt.is_object() || !historyBanner(h,L"压缩") || !snapshot(h,L"squash-result"))return fail(__LINE__);
    auto updated=desktop.version;
    // Dismissing the temporary notification must not remove the menu action.
    send(h,HISTORY_DISMISS,BM_CLICK);
    if(historyNotice.visible() || IsWindowVisible(GetDlgItem(h,HISTORY_UNDO)) ||
       !desktop.rewriteReceipt.is_object() || desktop.version!=updated)return fail(__LINE__);
    if(!invoke(true,true) || desktop.version!=updated)return fail(__LINE__);
    if(!invoke(true,false) || desktop.version!=original || rows.size()!=4 || desktop.rewriteReceipt.is_object() ||
       !historyBanner(h,L"压缩",false))
        return fail(__LINE__);
    return true;
}
