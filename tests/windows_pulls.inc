// Only the HTTP response is synthetic. Exercise the normal parser, modal
// toolbar route, delayed completion, keyboard input and native clipboard.
struct PullDriver {
    int step=0;
    ULONGLONG deadline=GetTickCount64()+12000;
    static Json page(int first,int count) {
        const char* titles[]={"优化侧栏导航与键盘焦点","修复深色主题下的分隔线","更新仓库列表的空状态",
            "为拉取请求添加快捷键","同步远程分支时保留选中项","改进网络断开时的提示","支持 Markdown 表格预览",
            "移除重复的仓库刷新请求","增加高分屏图标资源","更新首次运行指南"};
        Json raw=Json::array();
        for(int i=0;i<count;++i) {
            int n=first-i;
            raw.push_back({{"number",n},{"state","open"},{"title",titles[i%10]},
                {"user",{{"login",n==42?"lin-demo":i%2?"river-demo":"octo-demo"}}},{"draft",n%5==1},
                {"head",{{"sha",std::string(40,"abcdef0123456789"[i%16])},{"label",n==42?"lin-demo:feature/navigation":"octo-lab:fix/"+std::to_string(n)}}},
                {"base",{{"ref","main"}}},{"created_at","2026-12-27T17:00:00Z"},
                {"body","## 改动说明\n缩窄侧栏时保留当前仓库和分支，键盘焦点跟随选择。\n\n- 使用 **Tab** 在列表与搜索框之间移动\n- 按 `Esc` 返回工作区"}});
        }
        auto result=mygh::render({{"op","reviewPulls"},{"repo","octo-lab/desktop"}},raw);
        result["ok"]=true;return result;
    }
    static Json outcomes(const PullChecks& checks) {
        Json results=Json::object();
        std::string states[]={"success","pending","failure","none","pending","success","failure","unknown"};
        size_t n=0;
        for(auto& sha:checks.running) {
            auto state=states[n++%8];
            results[sha]={{"state",state}};
            if(state=="none" || state=="unknown")continue;
            results[sha]["total"]=3;
            results[sha]["items"]=Json::array({{{"name","Windows · x64"},{"state",state}},
                {{"name","Android · ARM64"},{"state","success"}},{{"name","核心集成测试"},{"state","success"}}});
        }
        return {{"ok",true},{"checks",results}};
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<PullDriver*>(GetPropW(owner,L"PullDriver"));
        if(!driver)return;
        auto check=[](bool ok,int line){if(!ok){std::cerr<<"PR window check failed at "<<line<<std::endl;std::exit(229);}};
        check(GetTickCount64()<driver->deadline,__LINE__);
        auto h=pickerTestPopup(owner);
        if(!h || h==owner || !IsWindowVisible(h))return;
        auto ready=[&]{return IsWindowEnabled(GetDlgItem(h,IDOK));};
        if(driver->step==0 && GetDlgItem(h,PICKER_LIST)) {
            ++driver->step;
            auto& picker=*reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
            auto finish=[&](Json result){
                check(picker.pullTask.valid(),__LINE__);
                picker.simulated.set_value(std::move(result));SendMessageW(h,WM_TIMER,2,0);
            };
            check(picker.tabs() && !picker.pullTask.valid() && picker.accountId=="101",__LINE__);
            set(h,QUERY,L"pins");
            int branch=picker.selectedRow(h);
            send(h,PICKER_PULLS,BM_CLICK);
            check(picker.pullTab && picker.pullTask.valid() && !ready(),__LINE__);
            send(h,PICKER_BRANCHES,BM_CLICK);
            finish(page(42,30));
            check(!picker.pullTab && text(h,QUERY)==L"pins" && branch>=0 && picker.selectedRow(h)==branch,__LINE__);
            send(h,PICKER_PULLS,BM_CLICK);
            check(picker.checks.running.size()==16 && picker.checks.task.valid(),__LINE__);
            auto focus=GetFocus();
            auto pointIn=[&](int pos) {
                RECT bounds{};
                check(send(h,PICKER_LIST,LB_GETITEMRECT,pos,LPARAM(&bounds))!=LB_ERR,__LINE__);
                return MAKELPARAM(px(h,20),bounds.top+(picker.headings.at(pos).empty()?0:picker.headerHeight(h))+px(h,14));
            };
            auto titleBar=MAKELPARAM(px(h,18),px(h,10));
            check(picker.headings.front()==L"octo-lab/desktop" && picker.hitRow(h,titleBar)==-1 &&
                  picker.hitRow(h,pointIn(0))==0 && text(h,PICKER_ADD).find(L"F5")!=std::wstring::npos,__LINE__);
            send(h,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,titleBar);
            send(h,PICKER_LIST,WM_LBUTTONUP,0,titleBar);
            check(picker.choice==-1 && GetFocus()==focus,__LINE__);
            auto original=picker.pullTarget(h);
            check(original && original->number=="42" && original->index==0,__LINE__);
            picker.pulls.front().data["sha"]=std::string(40,'f');
            check(original!=picker.pullTarget(h),__LINE__);
            picker.pulls.front().data["sha"]=original->sha;
            check(original==picker.pullTarget(h),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_F1);
            auto& card=picker.quick;
            check(card.index==0 && IsWindowVisible(card.window) && GetFocus()==focus &&
                  card.checks.at("state")=="loading",__LINE__);
            picker.checks.simulated.set_value(outcomes(picker.checks));SendMessageW(h,WM_TIMER,3,0);
            check(!picker.checks.task.valid() && card.checks.at("state")=="success" &&
                  text(card.window,DETAIL).find(L"改动说明")!=std::wstring::npos && snapshot(card.window,L"pull-quick"),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_DOWN);
            send(h,PICKER_LIST,WM_KEYDOWN,VK_DOWN);
            check(GetFocus()==GetDlgItem(h,PICKER_LIST) && card.keyboard && card.index==1 &&
                  card.pr.at("number")=="41" && picker.pullTarget(h)!=original,__LINE__);
            auto overFirst=pointIn(0);
            send(h,PICKER_LIST,WM_MOUSEMOVE,0,overFirst);
            send(h,PICKER_LIST,WM_MOUSEHOVER,0,overFirst);SendMessageW(h,WM_TIMER,4,0);
            check(card.index==1 && card.keyboard && picker.selectedRow(h)==1,__LINE__);
            send(h,PICKER_LIST,WM_KEYDOWN,VK_END);
            check(card.index==29 && card.pr.at("number")=="13",__LINE__);
            send(h,PICKER_LIST,WM_KEYDOWN,VK_HOME);
            check(card.index==0 && original==picker.pullTarget(h),__LINE__);
            send(h,PICKER_LIST,WM_KEYDOWN,VK_ESCAPE);
            check(!IsWindowVisible(card.window) && IsWindowVisible(h),__LINE__);
            send(h,PICKER_LIST,WM_KEYDOWN,VK_UP);
            check(GetFocus()==focus,__LINE__);
            auto hover=pointIn(1);
            send(h,PICKER_LIST,WM_MOUSEMOVE,0,hover);send(h,PICKER_LIST,WM_MOUSEHOVER,0,hover);
            check(card.index==1 && card.pr.at("draft") && card.checks.at("state")=="pending" &&
                  picker.selectedRow(h)==0 && GetFocus()==focus && snapshot(card.window,L"pull-quick-draft"),__LINE__);
            send(card.window,DETAIL,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(12,12));
            send(card.window,DETAIL,WM_LBUTTONUP,0,MAKELPARAM(12,12));
            check(GetFocus()==focus && IsWindowVisible(h),__LINE__);
            send(h,PICKER_LIST,WM_MOUSELEAVE);
            check(card.index==1,__LINE__);
            send(h,PICKER_BRANCHES,BM_CLICK);check(card.index==-1 && !IsWindowVisible(card.window),__LINE__);
            send(h,PICKER_PULLS,BM_CLICK);check(!picker.checks.task.valid(),__LINE__);
            check(picker.more && ready() && send(h,PICKER_LIST,LB_GETCOUNT)==30 &&
                  send(h,PICKER_LIST,LB_GETITEMHEIGHT,0)==px(h,47)+picker.headerHeight(h) &&
                  send(h,PICKER_LIST,LB_GETITEMHEIGHT,1)==px(h,47) && snapshot(h,L"pulls"),__LINE__);
            set(h,QUERY,L"#41");check(picker.selectedRow(h)==1 &&
                picker.pulls[1].detailHits==ChangeList::Spans{{0,3}} && snapshot(h,L"pulls-number"),__LINE__);
            send(h,PULL_MORE,BM_CLICK);
            check(picker.requestedPage==2,__LINE__);
            finish({{"ok",false},{"error","连接中断"}});
            check(picker.more && picker.loadedPage==1 && picker.selectedRow(h)==1 && IsWindowEnabled(GetDlgItem(h,PULL_MORE)),__LINE__);
            send(h,PULL_MORE,BM_CLICK);finish(page(13,2));
            check(!picker.more && picker.pulls.size()==31 && picker.selectedRow(h)==1,__LINE__);
            set(h,QUERY,L"4");check(picker.selectedRow(h)==0,__LINE__);
            set(h,QUERY,L"12");check(picker.selectedRow(h)==30 && send(h,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
            set(h,QUERY,L"main");check(!picker.pulls[0].routeHits.empty() &&
                picker.pulls[0].route.substr(picker.pulls[0].routeHits.front().first)==L"main",__LINE__);
            set(h,QUERY,L"navigationmain");check(!ready(),__LINE__);
            set(h,QUERY,L"导航");check(picker.selectedRow(h)==0 && snapshot(h,L"pulls-filter"),__LINE__);
            set(h,QUERY,L"unavailable");check(!ready() && IsWindowVisible(GetDlgItem(h,INFO)),__LINE__);
            check(text(h,PICKER_EXTRA)==L"清除筛选" && snapshot(h,L"pulls-missing"),__LINE__);
            send(h,PICKER_EXTRA,BM_CLICK);
            check(ready() && text(h,QUERY).empty() && GetFocus()==GetDlgItem(h,QUERY),__LINE__);
            send(h,QUERY,WM_KEYDOWN,VK_F5);finish(page(0,0));
            check(!ready() && picker.emptyAction()==Picker::Empty::branch && snapshot(h,L"pulls-empty"),__LINE__);
            SendMessageW(h,WM_COMMAND,IDOK,0);
            check(picker.choice==-1 && picker.proposed.empty() && IsWindowVisible(h),__LINE__);
            auto origin=desktop.origin,version=desktop.version;
            auto base=desktop.defaultBranch;
            desktop.defaultBranch="release/v2";desktop.version["branch"]="feature/pins";
            check(pullCompareUrl().empty() && picker.emptyAction()==Picker::Empty::web,__LINE__);
            desktop.origin["ahead"]=0;desktop.origin["behind"]=0;picker.filterPulls(h);
            check(picker.emptyAction()==Picker::Empty::compare &&
                  pullCompareUrl()=="https://github.com/octo-lab/desktop/compare/release%2Fv2...feature%2Fpins?expand=1" &&
                  snapshot(h,L"pulls-compare"),__LINE__);
            desktop.origin["ahead"]=1;check(pullCompareUrl().empty(),__LINE__);
            desktop.origin=origin;desktop.version=version;desktop.defaultBranch=base;
            send(h,PICKER_ADD,BM_CLICK);finish({{"ok",false},{"error","连接中断"}});
            check(!ready() && text(h,INFO)==L"连接中断" && !IsWindowVisible(GetDlgItem(h,PICKER_EXTRA)),__LINE__);
            send(h,PICKER_ADD,BM_CLICK);
            auto first=page(72,30);
            for(auto& row:first.at("pulls"))row["sha"]=std::string(40,'b');
            first["pulls"][1]["title"]="更新工具栏和仓库切换面板中的分支选择方式，同时保留展开区域中已有的输入与光标位置 🔎 精确命中";
            finish(std::move(first));
            check(picker.checks.task.valid() && picker.checks.values.empty(),__LINE__);
            send(h,PULL_MORE,BM_CLICK);finish(page(42,5));
            set(h,QUERY,L"精确命中");
            check(picker.selectedRow(h)==1 && !picker.pulls[1].titleHits.empty() && snapshot(h,L"pulls-long"),__LINE__);
            set(h,QUERY,L"@lin-demo");check(picker.selectedRow(h)==30 && send(h,PICKER_LIST,LB_GETCOUNT)==1 &&
                picker.pulls[30].detailHits==ChangeList::Spans{{8,17}} && snapshot(h,L"pulls-author"),__LINE__);
            set(h,QUERY,L"navigation");send(h,PICKER_BRANCHES,BM_CLICK);send(h,PICKER_PULLS,BM_CLICK);
            check(text(h,QUERY)==L"navigation" && picker.selectedRow(h)==30 && ready(),__LINE__);
            check(picker.pulls[30].routeHits.size()==1 && picker.hitRow(h,titleBar)==-1 &&
                send(h,PICKER_LIST,LB_GETITEMHEIGHT,0)==px(h,47)+px(h,19)+picker.headerHeight(h) &&
                snapshot(h,L"pulls-route"),__LINE__);
            auto point=pointIn(0);
            send(h,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,point);
            send(h,PICKER_LIST,WM_LBUTTONUP,0,point);
        } else if(driver->step==1 && GetDlgItem(h,PULL_META)) {
            ++driver->step;
            auto& form=*reinterpret_cast<PullReview*>(GetWindowLongPtrW(h,DWLP_USER));
            auto& checks=*form.checks;
            check(checks.running.size()==1 && checks.running.front()==std::string(40,'b'),__LINE__);
            checks.simulated.set_value(outcomes(checks));
            SendMessageW(h,WM_TIMER,3,0);
            check(checks.running.size()==1 && checks.running.front()==form.pr.at("sha").get<std::string>(),__LINE__);
            checks.simulated.set_value(outcomes(checks));
            SendMessageW(h,WM_TIMER,3,0);
            check(text(h,NEW_BRANCH)==L"pr-42" && ready() && text(h,PULL_ROUTE).find(L"SOCKS5")!=std::wstring::npos &&
                  text(h,DETAIL).find(L"改动说明")!=std::wstring::npos && snapshot(h,L"pull-detail"),__LINE__);
            SendMessageW(h,WM_TIMER,3,0);
            check(text(h,PULL_CHECKS).find(L"3 项检查")!=std::wstring::npos && IsWindowEnabled(GetDlgItem(h,PULL_CHECKS)),__LINE__);
            send(h,PULL_CHECKS,BM_CLICK);
            check(text(h,DETAIL).find(L"Android · ARM64")!=std::wstring::npos && snapshot(h,L"pull-checks"),__LINE__);
            send(h,PULL_CHECKS,BM_CLICK);
            check(text(h,DETAIL).find(L"改动说明")!=std::wstring::npos && ready(),__LINE__);
            set(h,NEW_BRANCH,L"main");check(!ready(),__LINE__);
            set(h,NEW_BRANCH,L"bad..name");check(!ready(),__LINE__);
            set(h,NEW_BRANCH,L"review/navigation");check(ready(),__LINE__);
            send(h,PULL_COPY,BM_CLICK);check(OpenClipboard(h),__LINE__);
            auto buffer=GetClipboardData(CF_UNICODETEXT);
            auto link=static_cast<const wchar_t*>(GlobalLock(buffer));
            bool copied=link && std::wstring_view(link)==L"https://github.com/octo-lab/desktop/pull/42";
            if(link)GlobalUnlock(buffer);
            CloseClipboard();check(copied,__LINE__);
            send(h,IDCANCEL,BM_CLICK);
        } else if(driver->step==2 && GetDlgItem(h,PICKER_LIST)) {
            ++driver->step;
            auto& picker=*reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
            set(h,QUERY,L"unused-branch-filter");
            send(h,PICKER_PULLS,BM_CLICK);
            check(picker.pullTask.valid() && !ready(),__LINE__);
            picker.simulated.set_value(page(0,0));SendMessageW(h,WM_TIMER,2,0);
            check(picker.emptyAction()==Picker::Empty::branch && !ready() && !picker.checks.task.valid(),__LINE__);
            send(h,PICKER_EXTRA,BM_CLICK);
        } else if(driver->step==3 && GetDlgItem(h,NEW_BRANCH)) {
            ++driver->step;
            check(text(h,NEW_BRANCH).empty() && !ready() && text(h,HEADING).find(L"main")!=std::wstring::npos,__LINE__);
            send(h,IDCANCEL,BM_CLICK);
        }
    }
};
