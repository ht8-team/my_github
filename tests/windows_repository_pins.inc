// Run before LibraryDriver installs its modal timer. Multiple checkouts have
// the same basename, and the active repository is never the pin target.
void repositoryPinWindows(HWND h) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Repository pin check failed at "<<line<<std::endl;std::exit(514);}
    };
    auto saved=std::move(repoLibrary);
    const auto indicators=preferences.repositoryIndicators;
    preferences.repositoryIndicators=false;
    const auto active=desktop.path,owner=recentOwner();
    const auto draft=desktop.draft(h);
    const auto version=desktop.version;
    const auto draftKey=desktop.draftKey;
    const auto status=text(h,STATUS);
    const std::string source="D:\\Code\\atlas",preview="C:\\Preview\\atlas",archive="D:\\Archive\\atlas";
    repoLibrary={};
    repoLibrary.remember(active,desktop.origin);
    repoLibrary.remember("C:\\Dev\\docs",{{"repo","octo-lab/docs"}});
    repoLibrary.remember("C:\\Dev\\mobile",{{"repo","octo-lab/mobile"}});
    repoLibrary.remember("C:\\Dev\\tools",Json::object());
    repoLibrary.remember("C:\\Dev\\assets",Json::object());
    repoLibrary.remember(archive,{{"repo","labs/atlas"}});
    repoLibrary.remember(source,{{"repo","octo-lab/atlas"}});
    repoLibrary.remember(preview,{{"repo","preview/atlas"}},true);
    repoLibrary.aliases[preview]="Release Candidate";
    repoLibrary.pinned={source};
    auto expected=repoLibrary;
    std::vector<std::wstring> entries;
    for(const auto& path:repoLibrary.paths)entries.push_back(wide(path));
    auto open=[&](Picker& picker) {
        auto panel=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker);
        check(panel!=nullptr,__LINE__);
        ShowWindow(panel,SW_SHOWNOACTIVATE);SetActiveWindow(panel);SetFocus(GetDlgItem(panel,QUERY));
        check(picker.selectedRow(panel)==0 && GetFocus()==GetDlgItem(panel,QUERY),__LINE__);
        return panel;
    };
    auto menu=[&](const std::string& path,bool pinned,bool up=false,bool down=false) {
        auto popup=RepositoryMenu{path}.build();
        auto state=[&](int id){return GetMenuState(popup,id,MF_BYCOMMAND);};
        check(state(pinned?LIB_UNPIN:LIB_PIN)==MF_ENABLED && state(pinned?LIB_PIN:LIB_UNPIN)==UINT(-1),__LINE__);
        if(pinned) {
            check(state(LIB_PIN_UP)!=UINT(-1) && state(LIB_PIN_DOWN)!=UINT(-1),__LINE__);
            check(bool(state(LIB_PIN_UP)&MF_GRAYED)==!up && bool(state(LIB_PIN_DOWN)&MF_GRAYED)==!down,__LINE__);
        }
        DestroyMenu(popup);
    };
    Picker picker{REPOSITORY,entries,0};
    auto panel=open(picker);
    auto count=[&]{return int(send(panel,PICKER_LIST,LB_GETCOUNT));};
    auto pathAt=[&](int row) {
        auto index=send(panel,PICKER_LIST,LB_GETITEMDATA,row);
        check(size_t(index)<entries.size(),__LINE__);
        return toUtf8(entries.at(index));
    };
    auto occurrences=[&](const std::string& path) {
        int hits=0;
        for(int row=0;row<count();++row)if(pathAt(row)==path)++hits;
        return hits;
    };
    auto workspace=[&] {
        return localMode && recentOwner()==owner && desktop.path==active && desktop.version==version &&
               desktop.draftKey==draftKey && desktop.draft(h)==draft && !desktop.task.valid() && repoLibrary==expected;
    };
    auto selectedPath=[&](const std::string& path) {
        return workspace() && IsWindowVisible(panel) && picker.choice==-1 && picker.entries==entries &&
               picker.selectedRow(panel)>=0 && pathAt(int(send(panel,PICKER_LIST,LB_GETCURSEL)))==path;
    };
    auto previewLabel=[&](bool pinned) {
        auto row=send(panel,PICKER_LIST,LB_GETCURSEL);
        auto size=send(panel,PICKER_LIST,LB_GETTEXTLEN,row);
        check(size>0,__LINE__);
        std::wstring label(size+1,L'\0');
        check(send(panel,PICKER_LIST,LB_GETTEXT,row,LPARAM(label.data()))==size,__LINE__);
        return label.find(wide(preview))!=label.npos && label.find(L"Release Candidate")!=label.npos &&
               (label.find(L"已置顶")!=label.npos)==pinned;
    };
    auto key=[&](int id,int code,bool shift=false) {
        auto control=GetDlgItem(panel,id);
        SetFocus(control);
        BYTE savedKeys[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
        if(shift)keys[VK_SHIFT]=0x80;
        check(GetKeyboardState(savedKeys) && SetKeyboardState(keys),__LINE__);
        check((send(panel,id,WM_GETDLGCODE,code)&DLGC_WANTMESSAGE)!=0,__LINE__);
        send(panel,id,WM_KEYDOWN,code);
        check(SetKeyboardState(savedKeys) && GetFocus()==control,__LINE__);
    };
    check(selectedPath(active) && picker.headings.at(0)==L"置顶" && pathAt(0)==source &&
          picker.headings.at(1)==L"最近使用" && occurrences(source)==1 && occurrences(preview)==2,__LINE__);
    menu(preview,false);menu(source,true);
    // The pin and the row are different targets. Pressing one and releasing
    // on the other must neither change the order nor open a repository.
    set(panel,QUERY,L"preview/atlas");
    RECT r{};
    check(count()==1 && selectedPath(preview) && send(panel,PICKER_LIST,LB_GETITEMRECT,0,LPARAM(&r))!=LB_ERR,__LINE__);
    int y=r.top+picker.headerHeight(panel)+picker.rowHeight(panel)/2;
    auto pin=MAKELPARAM(r.right-px(panel,15),y),name=MAKELPARAM(px(panel,38),y);
    auto click=[&](LPARAM start,LPARAM end) {
        send(panel,PICKER_LIST,WM_MOUSEMOVE,0,start);
        send(panel,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,start);
        send(panel,PICKER_LIST,WM_LBUTTONUP,0,end);
    };
    check(picker.pinHit(panel,0,pin) && !picker.pinHit(panel,0,MAKELPARAM(r.right-10,r.top+1)) &&
          !picker.pinHit(panel,0,MAKELPARAM(r.right-10,r.bottom-1)),__LINE__);
    click(pin,name);click(name,pin);
    check(selectedPath(preview) && !picker.pinPressed,__LINE__);
    click(pin,pin);
    expected.pinned={preview,source};
    check(selectedPath(preview) && previewLabel(true),__LINE__);
    send(panel,PICKER_LIST,WM_LBUTTONDBLCLK,MK_LBUTTON,name);
    send(panel,PICKER_LIST,WM_LBUTTONUP,0,name);
    check(selectedPath(preview) && previewLabel(true),__LINE__);
    click(pin,pin);
    expected.pinned={source};
    check(selectedPath(preview) && previewLabel(false),__LINE__);
    SetFocus(GetDlgItem(panel,QUERY));
    set(panel,QUERY,L"Candidate");
    check(count()==1 && selectedPath(preview) && previewLabel(false),__LINE__);
    picker.status.owner=owner+"-stale";
    SendMessageW(panel,WM_COMMAND,LIB_PIN,0);
    check(selectedPath(preview) && previewLabel(false),__LINE__);
    picker.status.owner=owner;
    send(panel,QUERY,EM_SETSEL,1,5);
    key(QUERY,'D');
    expected.pinned={preview,source};
    check(selectedPath(preview) && previewLabel(true) && text(panel,QUERY)==L"Candidate" &&
          send(panel,QUERY,EM_GETSEL)==MAKELONG(1,5),__LINE__);
    menu(preview,true,false,true);menu(source,true,true,false);
    set(panel,QUERY,L"atlas");
    check(count()==3 && occurrences(source)==1 && occurrences(preview)==1 && occurrences(archive)==1,__LINE__);
    for(int row=0;row<count();++row)if(pathAt(row)==preview)send(panel,PICKER_LIST,LB_SETCURSEL,row);
    SetFocus(GetDlgItem(panel,PICKER_LIST));
    check(selectedPath(preview) && snapshot(panel,L"repositories-pinned-filter"),__LINE__);
    key(PICKER_LIST,VK_DOWN,true);
    check(selectedPath(preview) && text(panel,QUERY)==L"atlas",__LINE__);
    key(PICKER_LIST,'D');
    expected.pinned={source};
    check(selectedPath(preview) && previewLabel(false) && count()==3 && text(panel,QUERY)==L"atlas",__LINE__);
    SendMessageW(panel,WM_COMMAND,LIB_PIN,0);
    expected.pinned={preview,source};
    check(selectedPath(preview) && count()==3 && text(panel,QUERY)==L"atlas",__LINE__);
    send(panel,PICKER_CLEAR,BM_CLICK);
    check(selectedPath(active) && picker.headings.at(0)==L"置顶" && picker.headings.at(1).empty() &&
          picker.headings.at(2)==L"最近使用" && pathAt(0)==preview && pathAt(1)==source &&
          occurrences(preview)==1 && occurrences(source)==1,__LINE__);
    send(panel,QUERY,WM_KEYDOWN,VK_DOWN);
    check(selectedPath(preview) && GetFocus()==GetDlgItem(panel,PICKER_LIST),__LINE__);
    key(PICKER_LIST,VK_DOWN,true);
    expected.pinned={source,preview};
    check(selectedPath(preview) && pathAt(0)==source && pathAt(1)==preview &&
          send(panel,PICKER_LIST,LB_GETCURSEL)==1 && snapshot(panel,L"repositories-pinned"),__LINE__);
    key(PICKER_LIST,VK_DOWN,true);
    check(selectedPath(preview),__LINE__);
    key(PICKER_LIST,VK_UP,true);
    expected.pinned={preview,source};
    check(selectedPath(preview) && pathAt(0)==preview && pathAt(1)==source,__LINE__);
    SendMessageW(panel,WM_COMMAND,LIB_UNPIN,0);
    expected.pinned={source};
    check(selectedPath(preview) && occurrences(preview)==2 && occurrences(source)==1,__LINE__);
    key(PICKER_LIST,'D');
    expected.pinned={preview,source};
    check(selectedPath(preview) && occurrences(preview)==1 && pathAt(0)==preview,__LINE__);
    DestroyWindow(panel);

    repositoryCommand(h,LIB_CLEAR,active);
    expected.recent.clear();expected.locations.clear();
    check(workspace(),__LINE__);
    Picker reopened{REPOSITORY,entries,0};
    panel=open(reopened);
    check(count()==int(entries.size()) && reopened.lastUsed.empty() && reopened.headings.at(0)==L"置顶" &&
          pathAt(0)==preview && pathAt(1)==source && occurrences(preview)==1 && occurrences(source)==1 &&
          repositoryTitle(preview)==L"Release Candidate" && workspace(),__LINE__);
    DestroyWindow(panel);
    repoLibrary=std::move(saved);preferences.repositoryIndicators=indicators;set(h,STATUS,status);
    std::cout<<"PASS repository pins: filtered shortcuts, path identity, ordering, recents and draft"<<std::endl;
}
