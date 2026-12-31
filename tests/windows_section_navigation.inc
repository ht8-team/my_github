// Send accelerators to the focused native control. The controller should
// wait for the matching Git result before moving focus into a different tab.
bool sectionKey(HWND h,int key) {
    auto field=GetFocus();
    if(!field || GetParent(field)!=h)return false;
    BYTE previous[256]{},ctrl[256]{};
    ctrl[VK_CONTROL]=0x80;
    if(!GetKeyboardState(previous) || !SetKeyboardState(ctrl))return false;
    bool claimed=(SendMessageW(field,WM_GETDLGCODE,key,0)&DLGC_WANTMESSAGE)!=0;
    SendMessageW(field,WM_KEYDOWN,key,1);
    SendMessageW(field,WM_KEYDOWN,key,1L<<30);
    if(key=='G')SendMessageW(field,WM_CHAR,7,1);
    return SetKeyboardState(previous) && claimed;
}
void sectionNavigationWindows(HWND h,const auto& settle) {
    auto check=[](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Section navigation failed at "<<line<<" focus="<<GetDlgCtrlID(GetFocus())
                 <<" history="<<localLog<<" row="<<desktop.cursor<<" op="<<desktop.operation<<std::endl;
        std::exit(482);
    };
    SetActiveWindow(h);
    auto list=GetDlgItem(h,ITEMS),summary=GetDlgItem(h,LOCAL_SUMMARY);
    auto draft=desktop.draft(h);
    auto version=desktop.version;
    auto choices=localView.choices;
    auto preview=patchView.preview;
    auto revision=desktop.revision;
    check(!localLog && desktop.cursor==1 && rows.at(1).at("staged")==true,__LINE__);
    SetFocus(summary);
    send(h,LOCAL_SUMMARY,EM_SETSEL,1,4);
    check(sectionKey(h,'1') && GetFocus()==list && !desktop.task.valid() && desktop.revision==revision,__LINE__);
    check(sectionKey(h,'2') && settle() && localLog && rows.size()==2 && GetFocus()==list,__LINE__);
    auto choose=[&](int row) {
        send(h,ITEMS,LB_SETCURSEL,row);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),LPARAM(list));
        check(desktop.task.valid() && desktop.operation=="diff",__LINE__);
    };
    choose(1);
    check(sectionKey(h,'G') && desktop.sectionJump && settle() && !localLog &&
          !desktop.sectionJump && !desktop.deferred && GetFocus()==summary &&
          send(h,LOCAL_SUMMARY,EM_GETSEL)==MAKELONG(1,4) && desktop.draft(h)==draft &&
          desktop.cursor==1 && patchView.preview==preview && localView.choices==choices &&
          snapshot(h,L"summary-from-history"),__LINE__);
    check(sectionKey(h,'2') && settle() && localLog && GetFocus()==list && desktop.cursor==1,__LINE__);
    SetFocus(GetDlgItem(h,LOG_FILES));
    revision=desktop.revision;
    check(sectionKey(h,'2') && GetFocus()==list && !desktop.task.valid() && revision==desktop.revision,__LINE__);
    // A later focus decision cancels a jump waiting behind a file read.
    choose(0);
    check(sectionKey(h,'G') && desktop.sectionJump,__LINE__);
    SetFocus(GetDlgItem(h,LOCAL_HISTORY));
    check(settle() && localLog && !desktop.sectionJump && !desktop.deferred &&
          GetFocus()==GetDlgItem(h,LOCAL_HISTORY) && desktop.cursor==0,__LINE__);
    SetFocus(list);
    SendMessageW(h,WM_COMMAND,MENU_VIEW,0);
    check(titleBar.openMenu==MENU_VIEW,__LINE__);
    for(size_t i=0;i<menuPane.entries.size();++i) {
        int row=menuPane.current();
        if(menuPane.selectable(row) && menuPane.entries[row].command==LOCAL_SUMMARY)break;
        send(h,MENU_PANE,WM_KEYDOWN,VK_DOWN);
    }
    int row=menuPane.current();
    check(menuPane.selectable(row) && menuPane.entries[row].command==LOCAL_SUMMARY &&
          menuPane.entries[row].shortcut==L"Ctrl+G" && snapshot(h,L"menu-summary-history"),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    check(settle() && !localLog && GetFocus()==summary && desktop.draft(h)==draft &&
          desktop.version==version && desktop.cursor==1 && localView.choices==choices,__LINE__);
    check(sectionKey(h,'2') && settle() && localLog && sectionKey(h,'1') && settle() && !localLog &&
          GetFocus()==list && desktop.cursor==1 && patchView.preview==preview,__LINE__);
    std::cout<<"PASS section shortcuts, history menu, delayed focus, draft selection and file position"<<std::endl;
}
