// Exercise the comparison dialog without depending on the main window's
// active list. Both sync directions use the same file but different tips.
void previewFileWindows(HWND h,PullPreview& view,bool published) {
    auto require=[](bool ok,int line) {
        if(!ok){std::cerr<<"Preview files failed at "<<line<<std::endl;std::exit(496);}
    };
    auto status=text(h,INFO);
    auto revision=view.patch.revision;
    auto request=view.fileRevision;
    auto target=view.fileAt(0);
    require(view.index==0 && target.available(true) && target.gitPath()=="src/workspace.cpp" &&
            IsWindowVisible(GetDlgItem(h,PR_FILE_ACTIONS)) && !view.fileAt(-1).valid(),__LINE__);
    view.verifying=true;
    require(!view.fileAt(0).valid(),__LINE__);
    view.verifying=false;
    require(view.patch.currentSource(h)==published,__LINE__);
    if(published) {
        int removed=CodeDriver{h,view.patch}.find(L"Workspace::refresh",L'-');
        auto link=view.patch.lineLink(view.patch.rowOf[removed],false);
        require(link.before && link.url=="https://github.com/octo-lab/desktop/blob/"+
                view.summary.value("common","")+"/src/workspace.cpp#L3",__LINE__);
        view.verifying=true;
        require(!view.patch.currentSource(h),__LINE__);
        view.verifying=false;
    }
    auto menu=target.menu();
    auto enabledItem=[&](int id) {
        auto value=GetMenuState(menu,id,MF_BYCOMMAND);
        require(value!=UINT(-1),__LINE__);
        return !(value&(MF_DISABLED|MF_GRAYED));
    };
    require(enabledItem(FILE_COPY_FULL) && enabledItem(FILE_EDITOR) && enabledItem(FILE_REVEAL) &&
            enabledItem(PR_RESET_FILES) && !enabledItem(FILE_DEFAULT_APP) &&
            GetMenuState(menu,DISCARD_SELECTED,MF_BYCOMMAND)==UINT(-1),__LINE__);
    require(enabledItem(LOG_WEB)==published && enabledItem(LOG_COPY_WEB)==published,__LINE__);
    DestroyMenu(menu);
    auto clipboard=[&](const std::wstring& expected) {
        require(Reader::acquireClipboard(h),__LINE__);
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto str=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool matches=str && expected==str;
        if(str)GlobalUnlock(data);
        CloseClipboard();
        return matches;
    };
    checkDiffHeader(h,L"src/workspace.cpp",view.headerTip,true);
    auto sequence=GetClipboardSequenceNumber();
    view.verifying=true;send(h,DIFF_COPY,BM_CLICK);
    require(pathShortcut(h,DIFF_COPY) && pathShortcut(h,LOG_FILES),__LINE__);
    view.verifying=false;
    require(sequence==GetClipboardSequenceNumber(),__LINE__);
    auto oldUrl=std::exchange(fixtureBrowserUrl,{});
    target.perform(h,LOG_WEB);
    if(published) {
        auto sha=view.syncing?view.reviewedTip:view.version.value("head","");
        auto url="https://github.com/octo-lab/desktop/blob/"+sha+"/src/workspace.cpp";
        require(sha.size()==40 && fixtureBrowserUrl==url && target.web==url,__LINE__);
        target.perform(h,LOG_COPY_WEB);
        require(clipboard(wide(url)),__LINE__);
    } else require(fixtureBrowserUrl.empty() && target.web.empty(),__LINE__);
    fixtureBrowserUrl=std::move(oldUrl);
    POINT anchor{};
    RECT row{},client{};
    auto list=GetDlgItem(h,LOG_FILES);
    require(menuRowAt(h,LOG_FILES,-1,anchor)==0 && GetClientRect(list,&client) &&
            send(h,LOG_FILES,LB_GETITEMRECT,0,(LPARAM)&row)!=LB_ERR,__LINE__);
    POINT empty{px(h,48),client.bottom-2};
    auto blank=MAKELPARAM(empty.x,empty.y);
    ClientToScreen(list,&empty);
    require(menuRowAt(h,LOG_FILES,MAKELPARAM(empty.x,empty.y),anchor)<0,__LINE__);
    auto point=MAKELPARAM(px(h,48),(row.top+row.bottom)/2);
    auto previous=std::exchange(externalTools.captured,{});
    send(h,LOG_FILES,WM_LBUTTONDBLCLK,MK_LBUTTON|MK_SHIFT,point);
    send(h,LOG_FILES,WM_LBUTTONDBLCLK,MK_LBUTTON,blank);
    require(externalTools.captured.program.empty(),__LINE__);
    send(h,LOG_FILES,WM_LBUTTONDBLCLK,MK_LBUTTON,point);
    require(externalTools.captured.command.ends_with(integrations::quotedPath(target.root/target.relative)),__LINE__);
    externalTools.captured=std::move(previous);

    auto pane=view.filePane(),other=view.syncing?Pane::pullFiles:Pane::syncFiles;
    int prior=panes.value(other);
    auto shortcut=[&](int key) {
        BYTE saved[256]{},keys[256]{};
        keys[VK_CONTROL]=0x80;
        require(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
        require(send(h,LOG_FILES,WM_GETDLGCODE,key)&DLGC_WANTMESSAGE,__LINE__);
        send(h,LOG_FILES,WM_KEYDOWN,key);
        require(SetKeyboardState(saved)!=FALSE,__LINE__);
    };
    shortcut('C');
    require(clipboard(L"src\\workspace.cpp"),__LINE__);
    require(pathShortcut(h,LOG_FILES) && copiedText(h,(target.root/target.relative).native()),__LINE__);
    set(h,INFO,status);
    auto drag=[&](int delta,bool cancel) {
        int x=view.grip.left+1,y=view.grip.top+12;
        SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        require(view.dragging && GetCapture()==h,__LINE__);
        auto end=MAKELPARAM(x+px(h,delta),y);
        SendMessageW(h,WM_MOUSEMOVE,MK_LBUTTON,end);
        SendMessageW(h,cancel?WM_CANCELMODE:WM_LBUTTONUP,0,end);
        require(!view.dragging && GetCapture()!=h,__LINE__);
    };
    shortcut('8');require(panes.value(pane)==245,__LINE__);
    shortcut('9');require(panes.value(pane)==250,__LINE__);
    drag(60,false);
    int enlarged=panes.value(pane);
    require(enlarged>250 && panes.value(other)==prior,__LINE__);
    drag(-35,true);
    require(panes.value(pane)==enlarged && snapshot(h,!view.syncing?L"preview-files-wide":
            view.incoming?L"sync-files-wide-incoming":L"sync-files-wide-outgoing"),__LINE__);
    SendMessageW(h,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(view.grip.left+1,view.grip.top+12));
    require(panes.value(pane)==250 && panes.value(other)==prior && view.index==0 &&
            send(h,LOG_FILES,LB_GETCURSEL)==0 && request==view.fileRevision &&
            revision==view.patch.revision && !view.task.valid(),__LINE__);
    std::cout<<"PASS comparison files: drag, cancel, reset, paths and editor, published="<<published<<std::endl;
}
