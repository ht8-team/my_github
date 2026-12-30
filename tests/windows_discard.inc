struct DiscardDriver {
    int command;
    bool cancel;
    const wchar_t* shot;
    int count;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+14000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Discard window failed at "<<line<<" with "<<rows.size()<<" rows"<<std::endl;std::exit(241);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto s=reinterpret_cast<DiscardDriver*>(GetPropW(owner,L"DiscardDriver"));
        if(!s || s->seen)return;
        check(GetTickCount64()<s->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,DISCARD_LIST))return;
        if(!IsWindowEnabled(GetDlgItem(h,IDOK))) {
            if(text(h,IDCANCEL)==L"关闭") {
                std::cerr<<"Review failed: "<<toUtf8(text(h,DISCARD_LIST))<<std::endl;
                check(false,__LINE__);
            }
            return;
        }
        s->seen=true;
        auto body=text(h,DISCARD_LIST);
        bool restore=s->command==DISCARD_RESTORE;
        check(body.find(restore?L"重建   src/临时.txt":L"移除   src/临时.txt")!=body.npos,__LINE__);
        if(s->count>1)check(body.find(restore?L"移除   src/gone.txt":L"重建   src/gone.txt")!=body.npos,__LINE__);
        check(text(h,DISCARD_SCOPE).ends_with(L"main") && body.find(L"临时.txt")!=body.npos &&
            int(std::count(body.begin(),body.end(),L'\n'))==s->count-1,__LINE__);
        if(s->count>1)check(body.find(L"含暂存变更")!=body.npos && body.find(L"gone.txt")!=body.npos,__LINE__);
        if(s->command==DISCARD_ALL)check(GetFocus()==GetDlgItem(h,IDCANCEL) && body.find(L"[筛选外]")!=body.npos && body.find(L"keep.md")!=body.npos,__LINE__);
        else check(body.find(L"keep.md")==body.npos,__LINE__);
        check(text(h,IDOK).starts_with(s->command==DISCARD_RESTORE?L"恢复":L"丢弃") &&
            (!s->shot || snapshot(h,s->shot)),__LINE__);
        send(h,s->cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
template<class Settle>
void discardWindows(HWND h,bool night,Settle settle) {
    auto check=DiscardDriver::check;
    auto folder=night?"discard-dark":"discard-light";
    desktop.open(h,folder);
    check(settle() && rows.size()==5 && desktop.staged==2 && localView.selection==2,__LINE__);
    auto initial=desktop.version;
    auto original=rows;
    set(h,LOCAL_SUMMARY,L"草稿仍在");
    send(h,CF_TOGGLE_BAR,BM_CLICK);set(h,CF_QUERY,L"src/");
    check(settle() && changeList.indices.size()==4,__LINE__);
    int temp=-1;
    for(int i=0;i<4;++i)if(fileTarget(ITEMS,i).gitPath()=="src/临时.txt")temp=i;
    check(temp>=0,__LINE__);
    desktop.markFiles(h,temp,{},temp);
    check(settle(),__LINE__);
    auto background=backgroundFileMenu();
    check(GetMenuState(background,DISCARD_ALL,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(background,DISCARD_RESTORE,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    DestroyMenu(background);
    auto action=[&](int command,bool cancel,const wchar_t* shot,int count) {
        DiscardDriver driver{command,cancel,shot,count};
        check(SetPropW(h,L"DiscardDriver",&driver) && SetTimer(h,98,45,DiscardDriver::tick),__LINE__);
        if(command==DISCARD_SELECTED && count==1)send(h,ITEMS,WM_KEYDOWN,VK_DELETE);
        else if(command==DISCARD_SELECTED)FileBatch::current().perform(h,command);
        else if(command==DISCARD_ALL) {
            BYTE saved[256]{},down[256]{};down[VK_CONTROL]=down[VK_SHIFT]=0x80;
            check(GetKeyboardState(saved) && SetKeyboardState(down),__LINE__);
            MSG msg{};
            send(h,CF_QUERY,WM_KEYDOWN,VK_BACK);
            check(!PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_NOREMOVE),__LINE__);
            send(h,ITEMS,WM_KEYDOWN,VK_BACK);
            send(h,ITEMS,WM_KEYDOWN,VK_BACK,1L<<30);
            check(SetKeyboardState(saved)!=FALSE,__LINE__);
            check(PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && msg.wParam==DISCARD_ALL,__LINE__);
            DispatchMessageW(&msg);
            check(!PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_NOREMOVE),__LINE__);
        } else SendMessageW(h,WM_COMMAND,command,0);
        KillTimer(h,98);RemovePropW(h,L"DiscardDriver");
        check(driver.seen && settle() && text(h,LOCAL_SUMMARY)==L"草稿仍在" &&
            text(h,CF_QUERY)==L"src/" && desktop.version.at("head")==initial.at("head"),__LINE__);
    };
    action(DISCARD_SELECTED,true,L"discard-single",1);
    selectVisibleChanges(h);
    check(changeList.marked.size()==4 && FileBatch::current().targets.size()==3,__LINE__);
    action(DISCARD_ALL,true,L"discard-all",4);
    check(rows==original && desktop.version==initial && changeList.marked.size()==4,__LINE__);
    action(DISCARD_SELECTED,false,L"discard-selected",3);
    if(rows.size()!=1)std::cerr<<"Discard result: "<<toUtf8(text(h,STATUS))<<std::endl;
    check(rows.size()==1 && rows.front().at("path")=="keep.md" && localView.selection==1 &&
        desktop.staged==1 && changeList.emptyResult() && !changeList.multiple() &&
        !std::filesystem::exists(std::filesystem::path(folder)/L"src/临时.txt"),__LINE__);
    action(DISCARD_RESTORE,true,nullptr,3);
    check(rows.size()==1,__LINE__);
    action(DISCARD_RESTORE,false,L"discard-restore",3);
    check(rows.size()==5 && localView.selection==1 && localView.choices.at("keep.md") &&
        desktop.staged==2 && changeList.indices.size()==4 &&
        std::filesystem::exists(std::filesystem::path(folder)/L"src/临时.txt"),__LINE__);
}
