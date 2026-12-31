void draftEditWindows(HWND h) {
    auto check=[](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Draft editing failed at line "<<line<<" focus "<<GetDlgCtrlID(GetFocus())<<std::endl;
        std::exit(471);
    };
    auto initial=desktop.draft(h);
    auto checked=patchView.picked();
    auto summary=GetDlgItem(h,LOCAL_SUMMARY),body=GetDlgItem(h,LOCAL_BODY);
    auto ctrl=[&](int field,int key,bool shift=false) {
        BYTE saved[256]{},down[256]{};
        down[VK_CONTROL]=0x80;if(shift)down[VK_SHIFT]=0x80;
        check(GetKeyboardState(saved) && SetKeyboardState(down),__LINE__);
        check(send(h,field,WM_GETDLGCODE,key)&DLGC_WANTMESSAGE,__LINE__);
        send(h,field,WM_KEYDOWN,key,1);send(h,field,WM_CHAR,key-'A'+1,1);
        send(h,field,WM_KEYUP,key,1);
        check(SetKeyboardState(saved)!=FALSE,__LINE__);
    };
    auto selection=[&](int id,DWORD first,DWORD last) {
        return spelling.selection(h,id)==CommitSpelling::Selection{first,last};
    };
    auto enabledEntry=[&](int id) {
        auto entries=menuEntries(h,MENU_EDIT);
        return std::any_of(entries.begin(),entries.end(),[&](const auto& e){return e.command==id && e.enabled;});
    };
    SetFocus(summary);set(h,LOCAL_SUMMARY,L"");
    for(auto c:std::wstring_view(L"Fix"))send(h,LOCAL_SUMMARY,WM_CHAR,c,1);
    send(h,LOCAL_SUMMARY,EM_REPLACESEL,TRUE,LPARAM(L" icon"));
    check(text(h,LOCAL_SUMMARY)==L"Fix icon" && enabledEntry(WM_UNDO) && !enabledEntry(DRAFT_REDO),__LINE__);
    ctrl(LOCAL_SUMMARY,'Z');
    check(text(h,LOCAL_SUMMARY)==L"Fix" && selection(LOCAL_SUMMARY,3,3),__LINE__);
    ctrl(LOCAL_SUMMARY,'Z');
    check(text(h,LOCAL_SUMMARY).empty() && !enabledEntry(WM_UNDO) && enabledEntry(DRAFT_REDO),__LINE__);
    ctrl(LOCAL_SUMMARY,'Y');ctrl(LOCAL_SUMMARY,'Z',true);
    check(text(h,LOCAL_SUMMARY)==L"Fix icon" && !enabledEntry(DRAFT_REDO),__LINE__);
    SetFocus(body);set(h,LOCAL_BODY,L"修正图标\r\n保留说明");
    send(h,LOCAL_BODY,EM_SETSEL,2,4);
    send(h,LOCAL_BODY,EM_REPLACESEL,TRUE,LPARAM(L"图标颜色 🎨"));
    auto revised=text(h,LOCAL_BODY);
    check(revised==L"修正图标颜色 🎨\r\n保留说明",__LINE__);
    ctrl(LOCAL_BODY,'Z');
    check(selection(LOCAL_BODY,2,4) && enabledEntry(WM_CUT) && enabledEntry(DRAFT_REDO) &&
        !enabledEntry(FILE_SELECT_ALL) && text(h,LOCAL_SUMMARY)==L"Fix icon",__LINE__);
    SendMessageW(h,WM_COMMAND,MENU_EDIT,0);
    check(titleBar.openMenu==MENU_EDIT && menuPane.current()>=0 &&
        menuPane.entries.at(menuPane.current()).command==DRAFT_REDO && snapshot(h,L"menu-edit-redo"),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    check(GetFocus()==body && text(h,LOCAL_BODY)==revised,__LINE__);
    ctrl(LOCAL_BODY,'A');
    check(selection(LOCAL_BODY,0,DWORD(revised.size())),__LINE__);
    menuCommand(h,WM_CUT);
    check(text(h,LOCAL_BODY).empty() && enabledEntry(WM_PASTE),__LINE__);
    menuCommand(h,WM_PASTE);
    check(text(h,LOCAL_BODY)==revised,__LINE__);
    menuCommand(h,WM_UNDO);
    check(text(h,LOCAL_BODY).empty(),__LINE__);
    auto ctx=spelling.context(h,LOCAL_BODY);
    auto popup=spelling.menu(h,ctx);
    check(GetMenuState(popup,CommitSpelling::Redo,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    DestroyMenu(popup);
    spelling.apply(h,ctx,CommitSpelling::Redo);
    check(text(h,LOCAL_BODY)==revised,__LINE__);
    menuCommand(h,EDIT_SELECT_TEXT);
    check(selection(LOCAL_BODY,0,DWORD(revised.size())),__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    check(!enabledEntry(WM_PASTE) && !enabledEntry(WM_UNDO) && !enabledEntry(WM_CUT),__LINE__);
    menuCommand(h,WM_CUT);menuCommand(h,WM_UNDO);menuCommand(h,WM_PASTE);
    check(GetFocus()==GetDlgItem(h,ITEMS) && text(h,LOCAL_BODY)==revised,__LINE__);
    SetFocus(summary);
    ctrl(LOCAL_SUMMARY,'Z');
    send(h,LOCAL_SUMMARY,WM_IME_STARTCOMPOSITION);
    send(h,LOCAL_SUMMARY,EM_REPLACESEL,TRUE,LPARAM(L" 导"));
    send(h,LOCAL_SUMMARY,EM_REPLACESEL,TRUE,LPARAM(L"航"));
    check(!send(h,LOCAL_SUMMARY,EM_CANUNDO),__LINE__);
    send(h,LOCAL_SUMMARY,WM_IME_ENDCOMPOSITION);
    check(text(h,LOCAL_SUMMARY)==L"Fix 导航" && !enabledEntry(DRAFT_REDO),__LINE__);
    ctrl(LOCAL_SUMMARY,'Z');
    check(text(h,LOCAL_SUMMARY)==L"Fix",__LINE__);
    auto previous=selected;selected=previous?0:1;
    check(!send(h,LOCAL_SUMMARY,EM_REDO) && !send(h,LOCAL_BODY,WM_UNDO),__LINE__);
    selected=previous;
    check(text(h,LOCAL_BODY)==revised && text(h,LOCAL_SUMMARY)==L"Fix",__LINE__);
    send(h,LOCAL_SUMMARY,EM_REPLACESEL,TRUE,LPARAM(L"!"));
    check(enabledEntry(WM_UNDO),__LINE__);
    desktop.restoreDraft(h,initial);
    check(!enabledEntry(WM_UNDO) && !enabledEntry(DRAFT_REDO) && desktop.draft(h)==initial &&
        patchView.picked()==checked,__LINE__);
    std::cout<<"PASS native draft undo and redo, selection, IME, clipboard, focus and account isolation"<<std::endl;
}
