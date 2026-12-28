// Real modal route and worker. The tracking refs point to a local fixture;
// creation is verified in pull_preview_tests without launching a browser.
struct PreviewDriver {
    int step=0;
    ULONGLONG deadline=GetTickCount64()+15000;
    HWND preview=nullptr;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"PR preview failed at line "<<line<<std::endl;std::exit(231);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<PreviewDriver*>(GetPropW(owner,L"PreviewDriver"));
        if(!driver)return;
        require(GetTickCount64()<driver->deadline,__LINE__);
        if(!driver->preview) {
            auto dialog=GetWindow(owner,GW_ENABLEDPOPUP);
            if(!dialog || dialog==owner || !GetDlgItem(dialog,PR_BASE))return;
            driver->preview=dialog;
        }
        auto h=driver->preview;
        auto& step=driver->step;
        if(step==2 || step==4) {
            auto picker=GetWindow(h,GW_ENABLEDPOPUP);
            if(!picker || picker==h || !IsWindowVisible(picker))return;
            require(GetDlgItem(picker,PICKER_LIST)!=nullptr,__LINE__);
            set(picker,QUERY,step==2?L"release/next":L"release/current");
            require(send(picker,PICKER_LIST,LB_GETCOUNT)==1 && !IsWindowVisible(GetDlgItem(picker,PICKER_EXTRA)),__LINE__);
            ++step;send(picker,IDOK,BM_CLICK);return;
        }
        auto state=reinterpret_cast<PullPreview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!state || !IsWindowVisible(h) || state->task.valid())return;
        auto ready=IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE;
        if(step==0) {
            require(state->base=="main" && state->files.size()==3 && ready && state->summary.at("commits")==2,__LINE__);
            require(state->patch.lines.size()>4 && state->patch.total==0 && snapshot(h,L"preview-pull"),__LINE__);
            auto select=[&](int index) {
                send(h,LOG_FILES,LB_SETCURSEL,index);
                SendMessageW(h,WM_COMMAND,MAKEWPARAM(LOG_FILES,LBN_SELCHANGE),0);
            };
            ++step;
            select(2);select(0);
            send(h,PR_LAYOUT,BM_CLICK);send(h,PR_SPACE,BM_CLICK);
            require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        } else if(step==1) {
            require(ready && state->index==0 && state->patch.split()!=localView.splitDiff &&
                    state->ignore!=localView.ignoreWhitespace && state->summary.at("commits")==2,__LINE__);
            bool found=false;
            for(auto& line:state->patch.lines)if(line.kind==L'+' && line.value.find(L"loadPinned")!=line.value.npos)found=true;
            require(found && snapshot(h,L"preview-pull-split"),__LINE__);
            ++step;send(h,PR_BASE,BM_CLICK);
        } else if(step==3) {
            require(state->base=="release/next" && ready && state->summary.at("commits")==1 &&
                    state->files.size()==1 && state->files.at(0).at("title")=="tests/workspace.cpp",__LINE__);
            SetWindowPos(h,nullptr,0,0,720,440,SWP_NOZORDER|SWP_NOMOVE);
            require(snapshot(h,L"preview-pull-small"),__LINE__);
            ++step;send(h,PR_BASE,BM_CLICK);
        } else if(step==5) {
            require(state->base=="release/current" && !ready && state->files.empty() &&
                    state->summary.at("commits")==0 && snapshot(h,L"preview-pull-empty"),__LINE__);
            ++step;send(h,IDCANCEL,BM_CLICK);
        }
    }
};
int previewWindows(HWND h) {
    auto before=desktop.version;
    bool split=localView.splitDiff,ignore=localView.ignoreWhitespace;
    if(!IsWindowVisible(GetDlgItem(h,EMPTY_ACTION)) || localView.suggestions.front().command!=PR_PREVIEW)return 232;
    PreviewDriver driver;
    if(!SetPropW(h,L"PreviewDriver",&driver) || !SetTimer(h,94,40,PreviewDriver::tick))return 233;
    send(h,EMPTY_ACTION,BM_CLICK);
    KillTimer(h,94);RemovePropW(h,L"PreviewDriver");
    if(driver.step!=6 || desktop.task.valid() || desktop.version!=before || split!=localView.splitDiff ||
       ignore!=localView.ignoreWhitespace || !rows.empty())return 234;
    return 0;
}
