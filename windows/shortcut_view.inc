// An offline reference, never a command launcher. Keep the exact operation
// and chord in the list's native string as well as in the drawn keycaps.
void ShortcutGuide::filter(HWND h) {
    auto previous=send(h,ITEMS,LB_GETCURSEL);
    auto keep=size_t(previous)<visible.size()?visible[previous]:nullptr;
    int group=int(send(h,OPT_NAV,LB_GETCURSEL));
    auto query=ChangeList::fold(text(h,QUERY));
    // "Ctrl + Shift + C" should work just like the compact menu caption.
    std::wstring normalized;
    for(size_t i=0;i<query.size();++i) {
        if(query[i]==L' ' || query[i]==L'\t') {
            auto after=query.find_first_not_of(L" \t",i);
            if(after==query.npos)break;
            if(!normalized.empty() && normalized.back()!=L'+' && query[after]!=L'+')normalized+=L' ';
            i=after-1;
        } else normalized+=query[i];
    }
    query=std::move(normalized);
    std::vector<std::wstring> terms;
    for(size_t start=0;start<query.size();) {
        auto pos=query.find_first_not_of(L" \t",start);
        if(pos==query.npos)break;
        start=query.find_first_of(L" \t",pos);
        terms.push_back(query.substr(pos,start-pos));
    }
    send(h,ITEMS,WM_SETREDRAW,FALSE);
    send(h,ITEMS,LB_RESETCONTENT);
    visible.clear();
    int selectedRow=0;
    for(auto& item:bindings) {
        if(group>0 && item.group!=group)continue;
        auto name=std::wstring(names[item.group])+L"    "+item.title+L"    "+item.keys;
        auto lower=ChangeList::fold(name);
        if(!std::all_of(terms.begin(),terms.end(),[&](const auto& term){return lower.find(term)!=lower.npos;}))continue;
        auto pos=send(h,ITEMS,LB_ADDSTRING,0,LPARAM(name.c_str()));
        if(pos<0)continue;
        if(&item==keep)selectedRow=int(pos);
        visible.push_back(&item);
    }
    if(!visible.empty())send(h,ITEMS,LB_SETCURSEL,selectedRow);
    send(h,ITEMS,WM_SETREDRAW,TRUE);
    auto list=GetDlgItem(h,ITEMS);
    ShowWindow(list,visible.empty()?SW_HIDE:SW_SHOWNA);
    ShowWindow(GetDlgItem(h,OPT_EMPTY),visible.empty()?SW_SHOWNA:SW_HIDE);
    enabled(h,SHORTCUT_COPY,!visible.empty());
    set(h,SHORTCUT_COUNT,std::to_wstring(visible.size())+L" 个快捷键");
    set(h,INFO,visible.empty()?L"请更换关键词或选择其他分类":L"选择一行可复制操作名和按键");
    RedrawWindow(list,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME);
    InvalidateRect(h,nullptr,TRUE);
}

void ShortcutGuide::draw(HWND h,const DRAWITEMSTRUCT& d) const {
    if(d.CtlID==OPT_NAV) {
        static constexpr int icons[]={PICKER_LIST,OPT_ACCOUNT,OPT_LIGHT,LOCAL_OPEN,BRANCH_PICK,
                                      LOCAL_CHANGES,FILE_JUMP,LOCAL_HISTORY,EMPTY_WEB};
        drawSettingsTab(h,d,names,icons);return;
    }
    auto dc=d.hDC;auto r=d.rcItem;
    if(d.CtlID!=ITEMS){fill(dc,r,border());return;}
    bool selected=(d.itemState&ODS_SELECTED)!=0;
    fill(dc,r,selected?highlight:surface);
    if(d.itemID>=visible.size())return;
    auto u=[&](int n){return px(h,n);};
    auto& item=*visible[d.itemID];
    int right=r.right-u(12),middle=(r.top+r.bottom)/2;
    std::wstring keys=item.keys;
    for(;;) {
        auto split=keys.rfind(L'+');
        auto key=split==keys.npos?keys:keys.substr(split+1);
        auto width=std::max(u(23),labelWidth(dc,key,compactBold)+u(14));
        RECT cap{right-width,middle-u(11),right,middle+u(11)};
        auto oldPen=SelectObject(dc,GetStockObject(DC_PEN));
        auto oldBrush=SelectObject(dc,GetStockObject(DC_BRUSH));
        SetDCPenColor(dc,border());SetDCBrushColor(dc,selected?surface:canvas);
        RoundRect(dc,cap.left,cap.top,cap.right,cap.bottom,u(7),u(7));
        SelectObject(dc,oldBrush);SelectObject(dc,oldPen);
        label(dc,cap,key,compactBold,ink,DT_CENTER);
        right=cap.left-u(4);
        if(split==keys.npos)break;
        keys.resize(split);
    }
    int left=r.left+u(12);
    if(send(h,OPT_NAV,LB_GETCURSEL)==All) {
        label(dc,{left,r.top,left+u(70),r.bottom},names[item.group],smallFont,muted);
        left+=u(76);
    }
    label(dc,{left,r.top,right-u(5),r.bottom},item.title,bodyFont,ink);
    if(!selected)fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
    if((d.itemState&ODS_FOCUS) && !(d.itemState&ODS_NOFOCUSRECT)) {
        InflateRect(&r,-2,-2);DrawFocusRect(dc,&r);
    }
}

LRESULT CALLBACK ShortcutGuide::input(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    auto h=GetParent(item);
    auto id=GetDlgCtrlID(item);
    if(msg==WM_GETDLGCODE || msg==WM_KEYDOWN) {
        bool ctrl=GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0;
        bool find=ctrl && w=='F',copy=id==ITEMS && ctrl && w=='C';
        bool enter=w==VK_RETURN && (id==ITEMS || id==QUERY);
        bool down=id==QUERY && w==VK_DOWN;
        if(find || copy || enter || down) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(find){SetFocus(GetDlgItem(h,QUERY));send(h,QUERY,EM_SETSEL,0,-1);}
            else if((enter && id==ITEMS) || copy) {
                if(!(l&(1L<<30)))send(h,SHORTCUT_COPY,BM_CLICK);
            } else if(send(h,ITEMS,LB_GETCOUNT)>0)SetFocus(GetDlgItem(h,ITEMS));
            return 0;
        }
    }
    if(msg==WM_CHAR && (w==6 || (id==ITEMS && w==3) || w=='\r'))return 0;
    return DefSubclassProc(item,msg,w,l);
}

INT_PTR CALLBACK ShortcutGuide::proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto guide=reinterpret_cast<ShortcutGuide*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        guide=reinterpret_cast<ShortcutGuide*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{SHORTCUT_COUNT,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索操作或按键，例如  比较  或  Ctrl+Shift+C");
        send(h,QUERY,EM_SETLIMITTEXT,128);
        for(int id:{QUERY,OPT_NAV,ITEMS})SetWindowSubclass(GetDlgItem(h,id),input,1,0);
        RECT nav{};GetClientRect(GetDlgItem(h,OPT_NAV),&nav);
        send(h,OPT_NAV,LB_SETITEMHEIGHT,0,std::min<int>(px(h,36),nav.bottom/int(std::size(names))));
        for(auto name:names)send(h,OPT_NAV,LB_ADDSTRING,0,LPARAM(name));
        send(h,OPT_NAV,LB_SETCURSEL,All);
        RECT list{};GetClientRect(GetDlgItem(h,ITEMS),&list);
        int count=std::max(1,int(list.bottom)/px(h,37));
        send(h,ITEMS,LB_SETITEMHEIGHT,0,list.bottom/count);
        guide->filter(h);
        SetFocus(GetDlgItem(h,QUERY));return FALSE;
    }
    if(!guide)return FALSE;
    if(msg==WM_DRAWITEM){guide->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
    if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==IDOK || id==IDCANCEL) {
        if(id==IDCANCEL && GetWindowTextLengthW(GetDlgItem(h,QUERY))) {
            set(h,QUERY,L"");SetFocus(GetDlgItem(h,QUERY));
        } else EndDialog(h,IDCANCEL);
        return TRUE;
    }
    if((id==OPT_NAV && HIWORD(w)==LBN_SELCHANGE) || (id==QUERY && HIWORD(w)==EN_CHANGE)) {
        guide->filter(h);return TRUE;
    }
    if(id==ITEMS && HIWORD(w)==LBN_SELCHANGE) {
        set(h,INFO,L"按 Ctrl+C 复制当前快捷键");return TRUE;
    }
    if(id==SHORTCUT_COPY || (id==ITEMS && HIWORD(w)==LBN_DBLCLK)) {
        auto row=send(h,ITEMS,LB_GETCURSEL);
        if(size_t(row)>=guide->visible.size())return TRUE;
        auto& choice=*guide->visible[row];
        auto value=std::wstring(choice.title)+L"    "+choice.keys;
        set(h,INFO,Reader::copyUnicode(h,value)?L"已复制操作名和按键":L"无法写入剪贴板，请重试");
        return TRUE;
    }
    return FALSE;
}
