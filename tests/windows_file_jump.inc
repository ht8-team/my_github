// Open the actual locator via both entry points. Nested PR/sync modals keep
// their own timer running, so skip the outer test driver while disabled.
struct FileJumpDriver {
    const wchar_t* query;
    const wchar_t* screen;
    int expected;
    bool keyboard,seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"File jump failed at "<<line<<std::endl;std::exit(428);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<FileJumpDriver*>(GetPropW(owner,L"FileJumpTest"));
        if(!self || self->seen)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,FILE_JUMP_COUNT))return;
        self->seen=true;
        auto& picker=*reinterpret_cast<FileJump*>(GetWindowLongPtrW(h,DWLP_USER));
        int prior=int(send(owner,LOG_FILES,LB_GETCURSEL));
        require(GetFocus()==GetDlgItem(h,QUERY) && picker.selectedIndex(h)==prior &&
            send(h,ITEMS,LB_GETCOUNT)==send(owner,LOG_FILES,LB_GETCOUNT),__LINE__);
        set(h,QUERY,L"-file-that-is-not-here-");
        require(IsWindowVisible(GetDlgItem(h,OPT_EMPTY)) && !IsWindowEnabled(GetDlgItem(h,IDOK)) &&
            !IsWindowVisible(GetDlgItem(h,ITEMS)) && picker.selectedIndex(h)<0,__LINE__);
        SendMessageW(h,WM_COMMAND,IDOK,0);
        require(IsWindow(h) && prior==send(owner,LOG_FILES,LB_GETCURSEL),__LINE__);
        if(self->expected<0) {
            require(snapshot(h,self->screen),__LINE__);send(h,IDCANCEL,BM_CLICK);return;
        }
        set(h,QUERY,L"");require(picker.selectedIndex(h)==prior,__LINE__);
        if(picker.entries.size()>500) {
            set(h,QUERY,L"workspace.cpp");
            require(picker.search.indices.size()==3 &&
                picker.entries.at(picker.selectedIndex(h)).path==L"src/workspace.cpp",__LINE__);
            set(h,QUERY,L"工作区");
            require(picker.search.indices.size()==1 && picker.entries.at(picker.selectedIndex(h)).path==L"文档/工作区.md",__LINE__);
        }
        set(h,QUERY,self->query);
        int count=int(send(h,ITEMS,LB_GETCOUNT));
        require(count>0 && IsWindowEnabled(GetDlgItem(h,IDOK)) &&
            (send(h,QUERY,WM_GETDLGCODE,VK_UP)&DLGC_WANTMESSAGE),__LINE__);
        send(h,QUERY,WM_KEYDOWN,VK_UP);require(send(h,ITEMS,LB_GETCURSEL)==count-1,__LINE__);
        send(h,QUERY,WM_KEYDOWN,VK_DOWN);require(send(h,ITEMS,LB_GETCURSEL)==0,__LINE__);
        for(int i=0;i<count && picker.selectedIndex(h)!=self->expected;++i)send(h,QUERY,WM_KEYDOWN,VK_DOWN);
        require(picker.selectedIndex(h)==self->expected && prior==send(owner,LOG_FILES,LB_GETCURSEL) &&
            snapshot(h,self->screen),__LINE__);
        if(self->keyboard)send(h,IDOK,BM_CLICK);
        else {
            RECT rect{};int pos=int(send(h,ITEMS,LB_GETCURSEL));
            require(send(h,ITEMS,LB_GETITEMRECT,pos,(LPARAM)&rect)!=LB_ERR,__LINE__);
            send(h,ITEMS,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(42,(rect.top+rect.bottom)/2));
        }
    }
    void run(HWND owner) {
        int prior=int(send(owner,LOG_FILES,LB_GETCURSEL));
        auto saved=changeList.query;
        require(canJumpToFile(owner) && IsWindowVisible(GetDlgItem(owner,FILE_JUMP)) &&
            IsWindowEnabled(GetDlgItem(owner,FILE_JUMP)),__LINE__);
        require(SetPropW(owner,L"FileJumpTest",this) && SetTimer(owner,198,35,tick),__LINE__);
        if(keyboard) {
            BYTE keys[256]{},old[256]{};keys[VK_CONTROL]=0x80;
            require(GetKeyboardState(old) && SetKeyboardState(keys),__LINE__);
            require(send(owner,LOG_FILES,WM_GETDLGCODE,'L')&DLGC_WANTMESSAGE,__LINE__);
            send(owner,LOG_FILES,WM_KEYDOWN,'L');
            require(SetKeyboardState(old)!=FALSE,__LINE__);
        } else send(owner,FILE_JUMP,BM_CLICK);
        KillTimer(owner,198);RemovePropW(owner,L"FileJumpTest");
        require(seen && send(owner,LOG_FILES,LB_GETCURSEL)==(expected<0?prior:expected) && changeList.query==saved,__LINE__);
        std::cout<<"PASS file locator: matched source index "<<expected<<", original "<<prior<<std::endl;
    }
};
void fileActivationWindows(HWND h,int id,bool available) {
    auto require=FileJumpDriver::require;
    int selectedRow=int(send(h,id,LB_GETCURSEL));
    auto target=fileTarget(id,selectedRow);
    RECT row{};
    require(target.valid() && target.available()==available &&
        send(h,id,LB_GETITEMRECT,selectedRow,(LPARAM)&row)!=LB_ERR,__LINE__);
    auto point=MAKELPARAM(px(h,48),(row.top+row.bottom)/2);
    externalTools.captured={};
    send(h,id,WM_LBUTTONDBLCLK,MK_LBUTTON|MK_CONTROL,point);
    if(id==ITEMS)send(h,id,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(12,row.top+3));
    send(h,id,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(45,30000));
    require(externalTools.captured.program.empty(),__LINE__);
    send(h,id,WM_LBUTTONDBLCLK,MK_LBUTTON,point);
    if(available)require(externalTools.captured.command.ends_with(integrations::quotedPath(target.root/target.relative)),__LINE__);
    else require(externalTools.captured.program.empty(),__LINE__);
    require(send(h,id,LB_GETCURSEL)==selectedRow,__LINE__);
    externalTools.captured={};externalTools.launched=0;
    std::cout<<"PASS file double click: "<<id<<" available="<<available<<std::endl;
}
void largeFileJumpWindows(HWND h,const auto& settle) {
    auto require=FileJumpDriver::require;
    desktop.open(h,"jump-desktop");
    require(settle() && rows.empty(),__LINE__);
    auto version=desktop.version;
    send(h,LOCAL_HISTORY,BM_CLICK);
    require(settle() && localLog && localView.files.size()==607,__LINE__);
    int target=0;
    for(const auto& entry:localView.files) {
        if(entry.at("title")=="tests/workspace.cpp")break;
        ++target;
    }
    require(target>600 && target<607,__LINE__);
    FileJumpDriver{L"wksp",L"jump-files",target,true}.run(h);
    require(settle() && desktop.fileIndex==target && IsWindowVisible(GetDlgItem(h,PATCH_VIEW)),__LINE__);
    // History has no staging payload. Check the actual read-only rendered
    // lines so a matching filename with a stale patch cannot pass.
    require(std::any_of(patchView.lines.begin(),patchView.lines.end(),[](const auto& line) {
        return line.kind==L'+' && line.newLine==1 && line.value==L"void testPinnedOrder();";
    }),__LINE__);
    require(snapshot(h,L"jump-selected"),__LINE__);
    FileJumpDriver{L"",L"jump-empty",-1,false}.run(h);
    require(!desktop.task.valid() && desktop.version==version && desktop.fileIndex==target,__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    require(settle() && !localLog && rows.empty() && !IsWindowVisible(GetDlgItem(h,FILE_JUMP)),__LINE__);
}
