// Reuse the staged worktree from branchActionsWindows. Feed GitHub-shaped
// responses through the production parser, filters, clipboard and status badge.
struct BranchPullDriver {
    enum Route { Renamed, All, Badge, Parent } route;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+14000;
    static Json row(int n,std::string repo,std::string ref,std::string target="main") {
        return {{"number",n},{"state","open"},{"title",n==72?"优化侧栏导航与键盘焦点":"同步工具栏的检查状态"},
            {"user",{{"login","lin-demo"}}},{"head",{{"sha",std::string(40,n==72?'a':'b')},
            {"ref",ref},{"label","octo-lab:"+ref},{"repo",{{"full_name",repo}}}}},
            {"base",{{"ref",target}}},{"created_at","2026-12-28T07:15:00Z"}};
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<BranchPullDriver*>(GetPropW(owner,L"BranchPullDriver"));
        if(!self)return;
        auto h=pickerTestPopup(owner);
        auto check=[&](bool ok,int line){
            if(ok)return;
            std::cerr<<"Branch PR failed at "<<line<<" route "<<self->route<<" "<<toUtf8(text(owner,STATUS))
                     <<" "<<toUtf8(text(h,INFO))<<std::endl;std::exit(423);
        };
        check(GetTickCount64()<self->deadline,__LINE__);
        if(self->seen || !h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,PICKER_LIST))return;
        self->seen=true;
        auto& picker=*reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
        auto finish=[&](Json raw) {
            check(picker.pullTask.valid(),__LINE__);
            auto data=mygh::render(picker.pageRequest(picker.requestedPage),raw);
            data["ok"]=true;
            picker.simulated.set_value(std::move(data));SendMessageW(h,WM_TIMER,2,0);
        };
        auto checks=[&] {
            check(picker.checks.task.valid(),__LINE__);
            picker.checks.simulated.set_value(PullDriver::outcomes(picker.checks));SendMessageW(h,WM_TIMER,3,0);
        };
        constexpr auto repo="octo-lab/desktop";
        constexpr auto ref="team/sidebar";
        auto main=row(72,repo,"main","release");
        auto other=row(73,repo,ref);
        auto foreign=row(75,"octo-lab/other",ref);
        if(self->route==Renamed) {
            check(!picker.pullTab && !picker.pullTask.valid(),__LINE__);
            set(h,QUERY,L"review-new");
            SendMessageW(h,WM_COMMAND,BRANCH_PULLS,0);
            check(picker.pullTab && picker.scopeRef==ref && picker.repo==repo && text(h,QUERY).empty() &&
                IsWindowVisible(GetDlgItem(h,PULL_SCOPE_CLEAR)),__LINE__);
            finish(Json::array({main,other,foreign,row(74,repo,"team/Sidebar")}));
            check(picker.pulls.size()==1 && picker.pulls[0].data.at("number")=="73",__LINE__);
            checks();
            check(snapshot(h,L"branch-pulls-filter"),__LINE__);
            set(h,QUERY,L"#99");
            check(IsWindowVisible(GetDlgItem(h,PICKER_CLEAR)) && picker.emptyAction()==Picker::Empty::clear,__LINE__);
            send(h,PICKER_CLEAR,BM_CLICK);
            check(!IsWindowVisible(GetDlgItem(h,PICKER_CLEAR)) && picker.scopeRef==ref && picker.selectedRow(h)==0 &&
                !picker.pullTask.valid() && IsWindowVisible(GetDlgItem(h,PULL_SCOPE_CLEAR)),__LINE__);
            send(h,PICKER_BRANCHES,BM_CLICK);
            check(text(h,QUERY)==L"review-new" && IsWindowVisible(GetDlgItem(h,PICKER_CLEAR)) &&
                  !IsWindowVisible(GetDlgItem(h,PULL_SCOPE_CLEAR)),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_F1);
            check(picker.repoTips.visible && picker.repoTips.content.find(L"#73")!=std::wstring::npos,__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_ESCAPE);
            auto target=picker.branchTarget(picker.selectedRow(h));
            check(target.pullUrl()=="https://github.com/octo-lab/desktop/pull/73",__LINE__);
            SendMessageW(h,WM_COMMAND,BRANCH_PULL_COPY,0);return;
        }
        if(self->route==All) {
            send(h,PICKER_PULLS,BM_CLICK);
            finish(Json::array({main,other,foreign,row(74,repo,ref,"release")}));
            checks();
            auto multiple=branchPulls.find(ref);
            check(multiple && multiple->count==2 && BranchTarget{"review-new"}.pullUrl().empty(),__LINE__);
            send(h,PICKER_BRANCHES,BM_CLICK);
            check(branchPulls.current() && branchPulls.current()->state=="success" &&
                snapshot(owner,L"foldout-branch-pulls"),__LINE__);
            SendMessageW(h,WM_COMMAND,IDCANCEL,0);return;
        }
        check(picker.pullTab && picker.scopeRef=="main" && picker.pageRequest(1).at("headRepo")==repo,__LINE__);
        if(self->route==Parent) {
            check(picker.repo=="team/desktop-notes",__LINE__);
            finish(Json::array({main}));
            check(picker.headings.front()==L"team/desktop-notes" &&
                BranchTarget{"main"}.pullUrl()=="https://github.com/team/desktop-notes/pull/72",__LINE__);
        } else {
            finish(Json::array({main,row(70,repo,"main","next")}));
            checks();
            check(picker.pulls.size()==2 && branchPulls.current() && branchPulls.current()->count==2 &&
                snapshot(h,L"branch-pulls-multiple"),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_F5);
            check(branchPulls.current() && picker.pullTask.valid(),__LINE__);
            picker.simulated.set_value({{"ok",false},{"error","刷新中断"}});
            SendMessageW(h,WM_TIMER,2,0);
            check(branchPulls.current() && branchPulls.current()->count==2 && !picker.pullError.empty(),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_F5);finish(Json::array({foreign}));
            check(!branchPulls.current() && picker.emptyAction()==Picker::Empty::all &&
                snapshot(h,L"branch-pulls-empty"),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_F5);
            auto retired=std::move(picker.simulated);
            send(h,PULL_SCOPE_CLEAR,BM_CLICK);
            retired.set_value({{"ok",true},{"pulls",Json::array()}});
            check(picker.scopeRef.empty() && !picker.pageRequest(1).contains("headRepo") &&
                !IsWindowVisible(GetDlgItem(h,PULL_SCOPE_CLEAR)),__LINE__);
            finish(Json::array({other}));
            check(picker.pulls.size()==1 && picker.pulls.front().data.at("number")=="73",__LINE__);
        }
        SendMessageW(h,WM_COMMAND,IDCANCEL,0);
    }
};
bool branchPullWindows(HWND h) {
    using Driver=BranchPullDriver;
    auto fail=[&](int line) {
        std::cerr<<"Branch PR window failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<std::endl;return false;
    };
    RECT previous{};GetWindowRect(h,&previous);
    MONITORINFO monitor{sizeof monitor};
    if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor))return fail(__LINE__);
    auto area=monitor.rcWork;
    SetWindowPos(h,nullptr,area.left,area.top,std::min<int>(960,area.right-area.left),
                 std::min<int>(660,area.bottom-area.top),SWP_NOZORDER);
    auto before=desktop.version;
    auto run=[&](Driver::Route route) {
        Driver driver{route};
        if(!SetPropW(h,L"BranchPullDriver",&driver) || !SetTimer(h,132,40,Driver::tick))return false;
        SendMessageW(h,WM_COMMAND,route==Driver::Parent || route==Driver::Badge?BRANCH_PULLS:BRANCH_PICK,0);
        KillTimer(h,132);RemovePropW(h,L"BranchPullDriver");
        return driver.seen && before==desktop.version && desktop.staged==1 && text(h,LOCAL_SUMMARY)==L"当前分支草稿";
    };
    if(!run(Driver::Renamed) || !OpenClipboard(h))return fail(__LINE__);
    auto memory=GetClipboardData(CF_UNICODETEXT);
    auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
    bool copied=value && std::wstring_view(value)==L"https://github.com/octo-lab/desktop/pull/73";
    if(value)GlobalUnlock(memory);
    EmptyClipboard();CloseClipboard();
    if(!copied || !run(Driver::All) || !snapshot(h,L"branch-pull-badge") || !branchBadgeReady(h))return fail(__LINE__);
    auto original=branchPulls.owner;
    branchPulls.owner="other";
    if(branchPulls.current() || branchBadgeReady(h) || !BranchTarget{"main"}.pullUrl().empty())return fail(__LINE__);
    branchPulls.owner=original;
    BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
    if(!GetKeyboardState(saved) || !SetKeyboardState(keys))return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,'R');
    MSG cmd{};
    if(!SetKeyboardState(saved) || !PeekMessageW(&cmd,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) ||
       LOWORD(cmd.wParam)!=BRANCH_PULL_WEB)return fail(__LINE__);
    if(!checkPopoverWindows(h) || !run(Driver::Badge))return fail(__LINE__);
    auto parents=repoLibrary.parents;
    repoLibrary.parents[desktop.path]={{"repo","team/desktop-notes"},{"branch","main"},{"id","202"},{"originId","101"}};
    if(branchPulls.find("team/sidebar") || !run(Driver::Parent))return fail(__LINE__);
    branchPulls.expires=1;branchPulls.expire(h);
    if(branchPulls.current() || !branchPulls.entries.empty())return fail(__LINE__);
    repoLibrary.parents=std::move(parents);
    SetWindowPos(h,nullptr,previous.left,previous.top,previous.right-previous.left,previous.bottom-previous.top,SWP_NOZORDER);
    std::cout<<"PASS branch PR filter, upstream, badges, multiple bases, late results and account isolation"<<std::endl;
    return true;
}
