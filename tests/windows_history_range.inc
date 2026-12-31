// Exercise the listbox subclass, including selection changes while a previous
// diff is still in flight. The fixture covers both sides of the first commit.
bool historyClick(HWND h,int index,WPARAM modifier) {
    RECT row{};
    if(send(h,ITEMS,LB_GETITEMRECT,index,(LPARAM)&row)==LB_ERR)return false;
    auto point=MAKELPARAM(px(h,46),(row.top+row.bottom)/2);
    send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON|modifier,point);
    send(h,ITEMS,WM_LBUTTONUP,modifier,point);
    return true;
}
bool historyKey(HWND h,int modifier,int key) {
    BYTE old[256]{},keys[256]{};
    keys[modifier]=0x80;
    if(!GetKeyboardState(old) || !SetKeyboardState(keys))return false;
    send(h,ITEMS,WM_KEYDOWN,key);
    return SetKeyboardState(old)!=FALSE;
}
bool historyRangeWindows(HWND h,const auto& wait) {
    auto fail=[](int line){std::cerr<<"History range check "<<line<<std::endl;return false;};
    if(rows.size()!=2 || desktop.cursor!=0)return fail(__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    auto head=rows.at(0).value("sha",""),root=rows.at(1).value("sha","");
    SendMessageW(h,WM_COMMAND,MENU_EDIT,0);
    if(!editMenuAt(EDIT_COPY_COMMITS))return fail(__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_DOWN);
    if(!editMenuAt(EDIT_SELECT_COMMITS))return fail(__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    if(!wait() || desktop.cursor!=0 || localView.commits.rows.size()!=2)return fail(__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    SendMessageW(h,WM_COMMAND,MENU_EDIT,0);
    if(!editMenuAt(EDIT_COPY_COMMITS) || !snapshot(h,L"menu-edit-commits"))return fail(__LINE__);
    RECT client{},last{};
    auto list=menuPane.list;
    if(!GetClientRect(list,&client) || (GetWindowLongPtrW(list,GWL_STYLE)&WS_VSCROLL) ||
       send(h,MENU_PANE,LB_GETITEMRECT,menuPane.entries.size()-1,LPARAM(&last))==LB_ERR ||
       last.bottom>client.bottom)return fail(__LINE__);
    auto dc=GetDC(list);
    auto font=uiFonts(h).compactFont;
    int required=0;
    for(const auto& entry:menuPane.entries)
        required=std::max(required,labelWidth(dc,entry.title,font)+labelWidth(dc,entry.shortcut,font)+px(h,40));
    ReleaseDC(list,dc);
    if(required>client.right)return fail(__LINE__);
    std::cout<<"PASS reopened history menu fits all labels and shortcuts without scrolling"<<std::endl;
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    if(GetFocus()!=GetDlgItem(h,ITEMS) || !copiedText(h,wide(head+"\r\n"+root)))return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    if(!wait() || localView.commits.multiple() || desktop.cursor!=0)return fail(__LINE__);
    std::cout<<"PASS Edit menu selects loaded commits and copies ordered IDs"<<std::endl;
    if(!historyClick(h,1,MK_SHIFT) || !wait() || desktop.cursor!=1 || !localView.commits.multiple() ||
       localView.summary.sha!=head || localView.summary.totals!=Json{{"added",9},{"removed",0}} ||
       localView.files.size()!=3 || !localView.summary.rangeInfo.value("base","missing").empty() ||
       !IsWindowVisible(GetDlgItem(h,LOG_INCLUDED)) || text(h,LOG_INCLUDED)!=L"计入 2" ||
       !snapshot(h,L"history-range"))return fail(__LINE__);
    auto menu=commitMenu(0);
    bool safe=GetMenuState(menu,LOG_COPY,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(menu,LOG_RESET,MF_BYCOMMAND)==UINT(-1) &&
        GetMenuState(menu,LOG_REVERT,MF_BYCOMMAND)==UINT(-1);
    DestroyMenu(menu);
    auto file=fileTarget(LOG_FILES,0);
    menu=file.menu();
    for(int id:{LOG_WEB,LOG_COPY_WEB}) {
        auto state=GetMenuState(menu,id,MF_BYCOMMAND);
        safe=safe && file.web.empty() && state!=UINT(-1) && (state&MF_GRAYED);
    }
    DestroyMenu(menu);
    if(!safe || !historyKey(h,VK_CONTROL,'C') || !OpenClipboard(h))return fail(__LINE__);
    auto data=GetClipboardData(CF_UNICODETEXT);
    auto copied=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
    bool matches=copied && wide(head+"\r\n"+root)==copied;
    if(copied)GlobalUnlock(data);
    CloseClipboard();
    if(!matches)return fail(__LINE__);
    send(h,LOG_EXPAND,BM_CLICK);
    if(!IsWindowVisible(GetDlgItem(h,LOG_MESSAGE)) ||
       text(h,LOG_MESSAGE).find(wide(root.substr(0,8)))==std::wstring::npos ||
       text(h,LOG_MESSAGE).find(wide(head.substr(0,8)))==std::wstring::npos)return fail(__LINE__);
    FileJumpDriver{L"src/wspcpp",L"jump-range",1,false}.run(h);
    if(!patchView.transition.frame || !patchView.lines.empty() || !localView.summary.file.is_null())return fail(__LINE__);
    if(!wait() || patchView.transition.deadline || desktop.fileIndex!=1 || localView.summary.file!=Json{{"added",7},{"removed",0}} ||
       localView.summary.totals.value("added",0)!=9 || !snapshot(h,L"history-range-files"))return fail(__LINE__);
    SendMessageW(h,WM_COMMAND,DIFF_SPACE,0);
    if(!wait() || !localView.commits.multiple() || localView.files.size()!=3 || desktop.fileIndex!=1)return fail(__LINE__);
    SendMessageW(h,WM_COMMAND,DIFF_SPACE,0);
    SetFocus(GetDlgItem(h,ITEMS));
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    if(localView.commits.multiple() || patchView.transition.frame || !desktop.previewQueued || !historyKey(h,VK_SHIFT,VK_UP) ||
       !wait() || desktop.cursor!=0 || localView.summary.totals.value("added",0)!=9)return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    return wait() && !localView.commits.multiple() && !IsWindowVisible(GetDlgItem(h,LOG_INCLUDED)) &&
        !IsWindowVisible(GetDlgItem(h,LOG_EXCLUDED)) && localView.summary.sha==head &&
        localView.summary.totals.value("added",0)==8 && !localView.expanded;
}
bool historyGapsWindows(HWND h,const auto& wait) {
    auto fail=[](int line){std::cerr<<"History gap check "<<line<<std::endl;return false;};
    SetFocus(GetDlgItem(h,ITEMS));
    send(h,ITEMS,LB_SETTOPINDEX,0);
    if(!historyClick(h,2,MK_CONTROL) || !wait() || localView.commits.contiguous() ||
       IsWindowVisible(GetDlgItem(h,PATCH_VIEW)) || IsWindowVisible(GetDlgItem(h,LOG_FILES)) ||
       IsWindowVisible(GetDlgItem(h,LOG_INCLUDED)) || IsWindowVisible(GetDlgItem(h,LOG_EXCLUDED)) ||
       !IsWindowVisible(GetDlgItem(h,LOG_FILL)) || !snapshot(h,L"history-disjoint"))return fail(__LINE__);
    send(h,LOG_FILL,BM_CLICK);
    if(!wait() || localView.commits.rows.size()!=3 || localView.commits.anchor!=0 ||
       IsWindowVisible(GetDlgItem(h,LOG_FILL)) || !localView.files.empty() ||
       localView.summary.rangeInfo.at("base")!=rows.at(3).at("sha"))return fail(__LINE__);
    if(!historyKey(h,VK_CONTROL,'A') || !wait() || localView.commits.rows.size()!=205 ||
       !localView.summary.rangeInfo.value("base","missing").empty() ||
       localView.summary.rangeInfo.at("extra")!=0)return fail(__LINE__);
    if(!historyClick(h,1,MK_CONTROL) || localView.commits.contiguous() ||
       !historyClick(h,1,MK_CONTROL) || !wait() || localView.commits.rows.size()!=205)return fail(__LINE__);
    return true;
}
