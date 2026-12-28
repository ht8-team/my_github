// The workflow verifies the resulting worktree independently with git check-ignore.
struct IgnoreDriver {
    std::wstring expected;
    const wchar_t* capture;
    bool cancel,seen=false;
    ULONGLONG until=GetTickCount64()+10000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Ignore check failed at "<<line<<", rows "<<rows.size()<<std::endl;std::exit(242);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto test=reinterpret_cast<IgnoreDriver*>(GetPropW(owner,L"IgnoreDriver"));
        if(!test || test->seen)return;
        check(GetTickCount64()<test->until,__LINE__);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg) || !GetDlgItem(dlg,IGNORE_RULES))return;
        test->seen=true;
        check(!(GetWindowLongPtrW(GetDlgItem(dlg,IGNORE_RULES),GWL_STYLE)&WS_VSCROLL) &&
            text(dlg,IGNORE_RULES)==test->expected && IsWindowEnabled(GetDlgItem(dlg,IDOK)) &&
            text(dlg,IGNORE_SCOPE).ends_with(L".gitignore") && (GetWindowLongPtrW(GetDlgItem(dlg,IGNORE_RULES),GWL_STYLE)&ES_READONLY) &&
            (!test->capture || snapshot(dlg,test->capture)),__LINE__);
        send(dlg,test->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
template<class Settle>
void ignoreWindows(HWND h,bool night,Settle settle) {
    auto check=IgnoreDriver::check;
    std::string folder=night?"ignore-dark":"ignore-light";
    IgnoreOption many{IgnoreOption::files,"",{}};
    for(int i=1;i<=20;++i)many.rules.push_back("/build/messages-"+std::to_string(i)+".txt");
    IgnoreReview review{many,folder};
    auto dialog=CreateDialogParamW(app,MAKEINTRESOURCEW(IGNORE_DIALOG),h,IgnoreReview::proc,(LPARAM)&review);
    check(dialog && send(dialog,IGNORE_RULES,EM_GETLINECOUNT)==20 &&
        (GetWindowLongPtrW(GetDlgItem(dialog,IGNORE_RULES),GWL_STYLE)&WS_VSCROLL),__LINE__);
    send(dialog,IGNORE_RULES,EM_LINESCROLL,0,20);
    check(send(dialog,IGNORE_RULES,EM_GETFIRSTVISIBLELINE)>0,__LINE__);
    DestroyWindow(dialog);
    desktop.open(h,folder);
    check(settle() && desktop.path==folder && rows.size()==8 && desktop.staged==1,__LINE__);
    auto initial=desktop.version;
    set(h,LOCAL_SUMMARY,L"保留已有草稿");
    auto find=[](std::string_view path) {
        for(int i=0;i<int(changeList.indices.size());++i)
            if(rows.at(changeList.source(i)).value("path","")==path)return i;
        return -1;
    };
    auto single=[&](std::string_view name) {
        auto pos=find(name);check(pos>=0,__LINE__);
        desktop.markFiles(h,pos,{},pos);
        check(settle(),__LINE__);
        IgnoreMenu item;
        auto menu=fileTarget(ITEMS,pos).menu(&item);
        check(GetMenuItemID(menu,0)==DISCARD_SELECTED && GetMenuItemID(menu,2)==FILE_IGNORE_FIRST && item.paths.size()==1 &&
            item.paths.front()==name && !item.options.empty(),__LINE__);
        if(name==".gitignore")check((GetMenuState(menu,FILE_IGNORE_FIRST,MF_BYCOMMAND)&MF_GRAYED) &&
            item.options.size()==1 && item.options.front().rules.empty(),__LINE__);
        if(name=="tmp/cache/debug.tmp")check(GetSubMenu(menu,3) &&
            GetMenuItemID(GetSubMenu(menu,3),0)==FILE_IGNORE_FIRST+1 && item.options.size()==4 &&
            item.options[1].label=="/tmp/cache" && item.options[2].label=="/tmp",__LINE__);
        DestroyMenu(menu);
        return item;
    };
    auto apply=[&](const IgnoreMenu& item,int choice,const wchar_t* rules,const wchar_t* shot,bool cancel=false) {
        IgnoreDriver driver{rules,shot,cancel};
        check(SetPropW(h,L"IgnoreDriver",&driver) && SetTimer(h,96,40,IgnoreDriver::tick),__LINE__);
        check(item.perform(h,FILE_IGNORE_FIRST+choice),__LINE__);
        KillTimer(h,96);RemovePropW(h,L"IgnoreDriver");
        check(driver.seen && settle() && desktop.version==initial && text(h,LOCAL_SUMMARY)==L"保留已有草稿" &&
            localView.selection==1 && localView.choices.at("tracked.txt"),__LINE__);
    };
    auto tmp=single("tmp/cache/debug.tmp");
    apply(tmp,2,L"/tmp/",nullptr,true);
    check(rows.size()==8 && find(".gitignore")==-1,__LINE__);
    apply(tmp,1,L"/tmp/cache/",L"ignore-folder");
    check(rows.size()==7 && find("tmp/cache/debug.tmp")==-1 && find("tmp/readme.txt")>=0 &&
        !localView.choices.at(".gitignore"),__LINE__);
    single(".gitignore");
    auto ext=single("trace.log");
    apply(ext,1,L"*.log",L"ignore-extension");
    check(rows.size()==5 && find("trace.log")==-1 && find("docs/build.log")==-1,__LINE__);
    int a=find("docs/调试[1].txt"),b=find("tmp/readme.txt"),c=find(".gitignore");
    check(c>=0 && a>c && b>a,__LINE__);
    desktop.markFiles(h,a,{a,b,c},a);
    IgnoreMenu group;
    auto menu=FileBatch::current().menu(&group);
    check(GetMenuItemID(menu,0)==DISCARD_SELECTED && GetMenuItemID(menu,2)==FILE_IGNORE_FIRST && group.options.size()==2 &&
        group.options.front().rules.size()==2 && group.options[1].label==".txt",__LINE__);
    DestroyMenu(menu);
    apply(group,0,L"/docs/调试\\[1\\].txt\r\n/tmp/readme.txt",L"ignore-files");
    check(rows.size()==3 && find("docs/调试1.txt")>=0 && find("docs/调试[1].txt")==-1,__LINE__);
    auto tracked=single("tracked.txt");
    apply(tracked,0,L"/tracked.txt",nullptr);
    apply(tracked,0,L"/tracked.txt",nullptr);
    check(rows.size()==3 && find("tracked.txt")>=0 && text(h,STATUS).find(L"已有这些规则")!=std::wstring::npos,__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle() && localLog && !localView.files.empty(),__LINE__);
    IgnoreMenu historyMenu;
    auto historyPopup=fileTarget(LOG_FILES,0).menu(&historyMenu);
    check(historyMenu.options.empty() && GetMenuState(historyPopup,FILE_IGNORE_FIRST,MF_BYCOMMAND)==UINT(-1),__LINE__);
    DestroyMenu(historyPopup);
}
