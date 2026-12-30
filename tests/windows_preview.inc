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
        if(GetPropW(h,L"FileJumpTest"))return;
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
            previewFileWindows(h,*state,true);
            auto select=[&](int index) {
                send(h,LOG_FILES,LB_SETCURSEL,index);
                SendMessageW(h,WM_COMMAND,MAKEWPARAM(LOG_FILES,LBN_SELCHANGE),0);
            };
            ++step;
            FileJumpDriver{L"workspace.cpp",L"jump-pr",2,true}.run(h);
            require(state->patch.transition.frame && state->patch.lines.empty() && !state->canCreate(),__LINE__);
            auto deadline=state->patch.transition.deadline;
            select(0);
            require(state->pending.is_object() && state->patch.transition.deadline==deadline,__LINE__);
            state->patch.transition.tick(h,deadline);
            require(state->patch.transition.slow && snapshot(h,L"preview-loading"),__LINE__);
            send(h,DIFF_OPTIONS,BM_CLICK);
            auto panel=state->options.panel;
            require(state->options.open() && IsWindowVisible(GetDlgItem(panel,DIFF_FIND)) &&
                    !IsWindowEnabled(GetDlgItem(panel,DIFF_REVIEW)),__LINE__);
            send(panel,DIFF_SPLIT,BM_CLICK);send(panel,DIFF_SPACE,BM_CLICK);
            require(IsDlgButtonChecked(panel,DIFF_SPACE)==BST_CHECKED && state->patch.split(),__LINE__);
            require(!IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
        } else if(step==1) {
            require(ready && !state->patch.transition.deadline && state->index==0 && state->patch.split()!=localView.splitDiff &&
                    state->ignore!=localView.ignoreWhitespace() && state->summary.at("commits")==2,__LINE__);
            require(state->options.open() && IsWindowEnabled(GetDlgItem(state->options.panel,DIFF_REVIEW)) &&
                    snapshot(h,L"preview-diff-options"),__LINE__);
            auto panel=state->options.panel;
            require(IsDlgButtonChecked(panel,DIFF_SYNTAX)==BST_CHECKED && !state->patch.spans.empty(),__LINE__);
            send(panel,DIFF_SYNTAX,BM_CLICK);
            require(state->patch.spans.empty() && !state->patch.highlightCode && patchView.highlightCode &&
                    !state->task.valid() && preferences.highlightCode,__LINE__);
            send(panel,DIFF_SYNTAX,BM_CLICK);
            send(state->options.panel,DIFF_SPACE,WM_KEYDOWN,VK_ESCAPE);
            require(!state->options.open() && GetFocus()==GetDlgItem(h,DIFF_OPTIONS),__LINE__);
            bool found=false,separate=false;
            for(auto& line:state->patch.lines)if(line.kind==L'+') {
                if(line.value.find(L"loadPinned")!=line.value.npos)found=true;
                if(line.value==L"void Panel::refresh(int id) {" && line.markCount==2) {
                    const auto& marks=state->patch.marks;
                    auto first=marks.at(line.firstMark),last=marks.at(line.firstMark+1);
                    separate=line.value.substr(first.start,first.end-first.start)==L"Panel" &&
                             line.value.substr(first.end,last.start-first.end)==L"::refresh(" &&
                             line.value.substr(last.start,last.end-last.start)==L"int id";
                }
            }
            require(found && separate && state->patch.language==syntax::Language::Cpp && !state->patch.spans.empty() &&
                    snapshot(h,L"preview-pull-split"),__LINE__);
            SetFocus(GetDlgItem(h,PATCH_VIEW));
            send(h,PATCH_VIEW,LB_SETCURSEL,-1);
            send(h,PATCH_VIEW,WM_KEYDOWN,VK_F7);
            require(state->patch.reviewing && state->patch.activeEdit==0 && state->patch.review.edits.size()==2 &&
                    !state->patch.total && !state->verifying && !state->task.valid(),__LINE__);
            SetFocus(GetDlgItem(h,REVIEW_NEXT));
            require(send(h,REVIEW_NEXT,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE,__LINE__);
            send(h,REVIEW_NEXT,WM_KEYDOWN,VK_RETURN);
            require(state->patch.activeEdit==1 && state->patch.rightSide && !state->verifying && state->canCreate() &&
                    GetFocus()==GetDlgItem(h,PATCH_VIEW) && snapshot(h,L"review-pull"),__LINE__);
            send(h,PATCH_VIEW,WM_KEYDOWN,VK_ESCAPE);
            require(!state->patch.reviewing && !IsWindowVisible(GetDlgItem(h,REVIEW_INFO)) && !state->task.valid(),__LINE__);
            CodeDriver{h,state->patch}.preview();
            send(h,DIFF_OPTIONS,BM_CLICK);
            send(state->options.panel,DIFF_FIND,BM_CLICK);
            auto query=GetDlgItem(h,DIFF_QUERY);
            require(!state->options.open() && state->patch.finding() && GetFocus()==query,__LINE__);
            set(h,DIFF_QUERY,L"preview context 035");
            require(IsWindowVisible(GetDlgItem(h,DIFF_CONTEXT)) && state->patch.hiddenHits==1 &&
                    state->patch.hits.empty() && (send(h,DIFF_CONTEXT,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE),__LINE__);
            SetFocus(GetDlgItem(h,DIFF_CONTEXT));send(h,DIFF_CONTEXT,WM_KEYDOWN,VK_RETURN);
            require(state->patch.beforeFull && state->patch.hits.size()==1 && !state->patch.hiddenHits &&
                    !state->task.valid() && !state->verifying && GetFocus()==query && state->canCreate(),__LINE__);
            send(h,DIFF_CONTEXT,BM_CLICK);
            require(!state->patch.beforeFull && state->patch.hiddenHits==1 && state->patch.hits.empty(),__LINE__);
            set(h,DIFF_QUERY,L"LOAD");
            require(text(h,DIFF_COUNT)==L"1 / 2" && state->patch.rightSide &&
                    (send(h,DIFF_QUERY,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE),__LINE__);
            send(h,DIFF_QUERY,WM_KEYDOWN,VK_RETURN);
            require(!state->verifying && text(h,DIFF_COUNT)==L"2 / 2" &&
                    snapshot(h,L"preview-search-split"),__LINE__);
            send(h,DIFF_QUERY,WM_KEYDOWN,VK_F3);
            require(state->patch.currentHit==0,__LINE__);
            BYTE original[256]{},keys[256]{};
            keys[VK_SHIFT]=0x80;
            require(GetKeyboardState(original) && SetKeyboardState(keys),__LINE__);
            send(h,DIFF_QUERY,WM_KEYDOWN,VK_RETURN);
            require(SetKeyboardState(original) && state->patch.currentHit==1,__LINE__);
            send(h,DIFF_PREV,BM_CLICK);
            require(state->patch.currentHit==0,__LINE__);
            send(h,DIFF_NEXT,BM_CLICK);
            send(h,DIFF_OPTIONS,BM_CLICK);
            send(state->options.panel,DIFF_UNIFIED,BM_CLICK);
            require(state->patch.currentHit==1 && !state->patch.split(),__LINE__);
            send(state->options.panel,DIFF_FIND,BM_CLICK);
            require(state->patch.currentHit==1 && GetFocus()==query,__LINE__);
            send(h,DIFF_QUERY,WM_KEYDOWN,VK_ESCAPE);
            require(!state->patch.finding() && GetFocus()==GetDlgItem(h,PATCH_VIEW) &&
                    state->patch.hits.empty(),__LINE__);
            keys[VK_SHIFT]=0;keys[VK_CONTROL]=0x80;
            require(SetKeyboardState(keys),__LINE__);
            send(h,PATCH_VIEW,WM_KEYDOWN,'F');
            require(SetKeyboardState(original) && GetFocus()==query && text(h,DIFF_QUERY)==L"LOAD",__LINE__);
            ++step;send(h,PR_BASE,BM_CLICK);
        } else if(step==3) {
            require(state->base=="release/next" && ready && state->summary.at("commits")==1 &&
                    state->files.size()==1 && state->files.at(0).at("title")=="tests/workspace.cpp",__LINE__);
            SetWindowPos(h,nullptr,0,0,720,440,SWP_NOZORDER|SWP_NOMOVE);
            auto footnote=text(h,PR_FOOTNOTE);
            require(footnote.ends_with(L"origin/release/next") && text(h,INFO)==L"本地预检未发现冲突" &&
                    footnote.find(wide(state->summary.value("baseTip","").substr(0,8)))!=footnote.npos,__LINE__);
            require(state->patch.bidi && IsWindowVisible(GetDlgItem(h,DIFF_NOTICE)) &&
                state->patch.lines.back().ending==PatchView::Ending::Missing,__LINE__);
            require(state->patch.finding() && !IsWindowVisible(GetDlgItem(h,DIFF_CONTEXT)) && text(h,DIFF_COUNT)==L"无匹配" &&
                    !IsWindowEnabled(GetDlgItem(h,DIFF_NEXT)) && snapshot(h,L"preview-search-empty"),__LINE__);
            send(h,DIFF_CLEAR,BM_CLICK);
            require(GetFocus()==GetDlgItem(h,DIFF_QUERY) && text(h,DIFF_QUERY).empty() &&
                    text(h,DIFF_COUNT).empty() && !IsWindowEnabled(GetDlgItem(h,DIFF_CLEAR)),__LINE__);
            set(h,DIFF_QUERY,L"pinned");
            require(state->patch.hits.size()==1 && snapshot(h,L"preview-search-small"),__LINE__);
            send(h,DIFF_NOTICE,BM_CLICK);
            require(state->patch.currentDirection==0 && text(h,DIFF_NOTICE).find(L"U+2066")!=std::wstring::npos &&
                state->patch.hits.size()==1 && state->canCreate() && !state->verifying && snapshot(h,L"preview-bidi"),__LINE__);
            send(h,DIFF_CLOSE,BM_CLICK);
            require(!state->patch.finding() && snapshot(h,L"preview-pull-small"),__LINE__);
            ++step;send(h,PR_BASE,BM_CLICK);
        } else if(step==5) {
            require(!IsWindowVisible(GetDlgItem(h,DIFF_NOTICE)) && !state->patch.bidi,__LINE__);
            require(state->base=="release/current" && !ready && state->files.empty() &&
                    state->summary.at("commits")==0 && snapshot(h,L"preview-pull-empty"),__LINE__);
            ++step;send(h,IDCANCEL,BM_CLICK);
        }
    }
};
int previewWindows(HWND h) {
    auto before=desktop.version;
    auto query=text(h,DIFF_QUERY);
    bool finding=localView.findDiff;
    bool split=localView.splitDiff,ignore=localView.ignoreWhitespace();
    if(!IsWindowVisible(GetDlgItem(h,EMPTY_ACTION)) || localView.suggestions.empty() ||
       localView.suggestions.front().command!=PR_PREVIEW)return 232;
    PreviewDriver driver;
    if(!SetPropW(h,L"PreviewDriver",&driver) || !SetTimer(h,94,40,PreviewDriver::tick))return 233;
    send(h,EMPTY_ACTION,BM_CLICK);
    KillTimer(h,94);RemovePropW(h,L"PreviewDriver");
    if(driver.step!=6 || desktop.task.valid() || desktop.version!=before || split!=localView.splitDiff ||
       ignore!=localView.ignoreWhitespace() || !rows.empty() || query!=text(h,DIFF_QUERY) || finding!=localView.findDiff)return 234;
    // Ctrl+Alt+P must not fall through to Ctrl+P (push).
    BYTE saved[256]{},keys[256]{};
    keys[VK_CONTROL]=keys[VK_MENU]=0x80;
    if(!GetKeyboardState(saved) || !SetKeyboardState(keys))return 235;
    send(h,ITEMS,WM_SYSKEYDOWN,'P');
    if(!SetKeyboardState(saved))return 236;
    MSG message{};
    if(!PeekMessageW(&message,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) || message.wParam!=PR_PREVIEW)return 237;
    PullPreview manual;
    if(!manual.ignore || !prefs::Settings::read(fixtureSettings).hideSpace[prefs::pullDiff])return 379;
    manual.base.clear();
    auto dlg=CreateDialogParamW(app,MAKEINTRESOURCEW(PR_PREVIEW_DIALOG),h,previewProc,(LPARAM)&manual);
    if(!dlg || manual.task.valid() || !text(dlg,PR_FOOTNOTE).empty() || IsWindowEnabled(GetDlgItem(dlg,IDOK)) ||
       !IsWindowEnabled(GetDlgItem(dlg,PR_BASE)) || !snapshot(dlg,L"preview-pull-choose"))return 238;
    DestroyWindow(dlg);
    return 0;
}
