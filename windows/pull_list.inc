// Members of Picker. List contents and requests live only for this popup.
// No PR data is shared across repositories or profiles.
struct PullRow {
    Json data;
    std::wstring title,byline,key,author,head,base,route;
    ChangeList::Spans titleHits,detailHits,routeHits;
    int rank(const ChangeList& search,std::wstring_view number,bool numeric) {
        titleHits.clear();detailHits.clear();routeHits.clear();
        if(search.query.empty())return 1;
        if(numeric) {
            auto id=wide(data.value("number",""));
            auto at=id.find(number);
            if(at==id.npos)return 0;
            detailHits.emplace_back(at==0 && search.query.front()==L'#'?0:int(at+1),int(at+number.size()+1));
            return id==number?70000:at==0?50000:40000;
        }
        int titleScore=search.rank(key,&titleHits),authorScore=search.rank(author,&detailHits);
        int from=search.rank(head),to=search.rank(base);
        int best=std::max({titleScore,authorScore,from,to});
        if(titleScore<best)titleHits.clear();
        if(authorScore<best)detailHits.clear();
        int offset=int(byline.find(L'@'));
        if(offset<0)detailHits.clear();
        for(auto& [a,b]:detailHits){a+=offset;b+=offset;}
        if(std::max(from,to)>std::max(titleScore,authorScore)) {
            // Never let a fuzzy match span the boundary between two refs.
            search.rank(from>=to?head:base,&routeHits);
            if(to>from)for(auto& [a,b]:routeHits) {
                a+=int(route.size()-base.size());b+=int(route.size()-base.size());
            }
        }
        return best;
    }
};
bool pullTab=false,more=false,settingQuery=false;
int loadedPage=0,requestedPage=0,branchSelection=-1;
std::wstring branchQuery,pullQuery,pullError;
std::string pullSelection,repo,accountId,pullFolder,pullOrigin,initialRef,scopeRef;
bool samePullTarget() const {
    return localMode && pullFolder==desktop.path && pullOrigin==desktop.origin.value("repo","") &&
        repo==desktop.contributionRepo() && (selected<0?accountId.empty():
        (!accounts.at(selected).contains("sshRepo") && accounts.at(selected).value("id","")==accountId));
}
Json pageRequest(int page) const {
    Json q={{"op","reviewPulls"},{"repo",repo},{"page",page}};
    if(!scopeRef.empty()){q["headRepo"]=pullOrigin;q["headRef"]=scopeRef;}
    return q;
}
int scopeHeight(HWND h) const {return pullTab && !scopeRef.empty()?px(h,38):0;}
std::vector<PullRow> pulls;
struct PullTarget {
    std::string repo,account,scope,number,sha;
    int row,index;
    bool operator==(const PullTarget&) const = default;
};
std::optional<PullTarget> pullTarget(HWND h) const {
    if(!pullTab || !samePullTarget())return {};
    int index=selectedRow(h);
    if(size_t(index)>=pulls.size())return {};
    const auto& pr=pulls[index].data;
    return PullTarget{repo,accountId,scopeRef,pr.value("number",""),pr.value("sha",""),
        int(send(h,PICKER_LIST,LB_GETCURSEL)),index};
}
PullQuick quick;
PullChecks checks;
void showQuick(HWND h,int row,bool keys) {
    if(!pullTab || size_t(row)>=headings.size()){quick.hide();return;}
    int i=int(send(h,PICKER_LIST,LB_GETITEMDATA,row));
    if(size_t(i)>=pulls.size()){quick.hide();return;}
    const auto& pr=pulls[i].data;
    quick.show(h,row,i,pr,checks.get(pr),keys,headings[row].empty()?0:headerHeight(h));
    if(quick.index!=i)quick.hide();
}
void startChecks(HWND h) {
    if(!pullTab || accountId.empty() || !samePullTarget())return;
    checks.queue(pulls,repo,accountId);
    if(checks.task.valid())SetTimer(h,3,100,nullptr);
}
void pollChecks(HWND h) {
    if(!checks.poll())return;
    KillTimer(h,3);
    if(!samePullTarget())return;
    branchPulls.updateChecks(GetParent(h),checks.values);
    if(foldout.branch)InvalidateRect(foldout.branch,nullptr,FALSE);
    if(pullTab) {
        InvalidateRect(GetDlgItem(h,PICKER_LIST),nullptr,FALSE);
        if(quick.index>=0)quick.update(checks.get(quick.pr));
        startChecks(h);
    }
}
std::future<Json> pullTask;
#ifdef MYGH_SCREEN_FIXTURE
std::promise<Json> simulated;
#endif
bool tabs() const {return !repo.empty();}
int tabHeight(HWND h) const {return tabs()?px(h,32):0;}
void bindRepo() {
    if(anchor!=BRANCH_PICK || merge || deleting || !desktop.origin.contains("repo"))return;
    repo=desktop.contributionRepo();pullFolder=desktop.path;pullOrigin=desktop.origin.value("repo","");
    if(selected>=0)accountId=accounts.at(selected).value("id","");
}
void rememberPull(HWND h) {
    int i=selectedRow(h);
    if(size_t(i)<pulls.size())pullSelection=pulls[i].data.value("number","");
}
void pullCaption(HWND h) const {
    auto label=std::wstring(desktop.forkParent().is_object()?L"上游拉取请求":L"拉取请求");
    if(loadedPage)label+=L"   "+std::to_wstring(pulls.size())+(more?L"+":L"");
    set(h,PICKER_PULLS,label);
    InvalidateRect(GetDlgItem(h,PICKER_PULLS),nullptr,FALSE);
}
enum class Empty { none,clear,branch,compare,web,all };
Empty emptyAction() const {
    if(!headings.empty() || pullTask.valid() || !pullError.empty() || !loadedPage)return Empty::none;
    if(!search.query.empty())return Empty::clear;
    if(!scopeRef.empty())return Empty::all;
    if(desktop.forkParent().is_object() && !pullCompareUrl().empty())return Empty::compare;
    if(canCreate() && !desktop.syncBranch().empty() && desktop.syncBranch()==desktop.displayDefault)return Empty::branch;
    return pullCompareUrl().empty()?Empty::web:Empty::compare;
}
void pullActions(HWND h) const {
    auto u=[&](int n){return px(h,n);};
    RECT r{};GetClientRect(h,&r);
    bool any=!headings.empty();
    auto action=emptyAction();
    const wchar_t* caption=L"在 GitHub 查看";
    std::wstring hint;
    switch(action) {
        case Empty::none:hint=pullError.empty()?L"正在加载拉取请求…":pullError;break;
        case Empty::all:
            caption=L"查看全部拉取请求";hint=more?L"还可以继续加载下一页。":L"可切换到全部请求，或按 F5 刷新。";break;
        case Empty::clear:
            caption=L"清除筛选";hint=more?L"可继续加载更多，或换个关键词试试。":L"试试其他编号、作者或分支名。";break;
        case Empty::branch:
            caption=L"新建分支…";hint=L"从 "+wide(desktop.displayDefault)+L" 新建分支，开始下一项工作。";break;
        case Empty::compare:
            caption=L"在 GitHub 比较 ↗";hint=desktop.forkParent().is_object()?L"比较当前分支与上游默认分支，发起拉取请求。":
                L"比较当前分支与默认分支，发起拉取请求。";break;
        case Empty::web:hint=L"请先确认本地分支已与 origin 同步。";break;
    }
    auto extra=GetDlgItem(h,PICKER_EXTRA);
    int mid=(r.bottom+tabHeight(h)+scopeHeight(h))/2;
    int y=any?r.bottom-u(39):mid+u(32);
    MoveWindow(extra,any?u(10):(r.right-u(152))/2,y,u(any?116:152),u(28),TRUE);
    MoveWindow(GetDlgItem(h,INFO),u(12),mid+u(3),r.right-u(24),u(29),TRUE);
    set(h,INFO,hint);set(h,PICKER_EXTRA,caption);
    ShowWindow(GetDlgItem(h,INFO),any?SW_HIDE:SW_SHOWNA);
    ShowWindow(GetDlgItem(h,IDOK),any?SW_SHOWNA:SW_HIDE);
    bool show=any || action!=Empty::none;
    enabled(h,PICKER_EXTRA,show);ShowWindow(extra,show?SW_SHOWNA:SW_HIDE);
    InvalidateRect(h,nullptr,TRUE);
}
void drawEmptyPulls(HWND h,HDC dc,const RECT& r) const {
    auto u=[&](int n){return px(h,n);};
    int mid=(r.bottom+tabHeight(h)+scopeHeight(h))/2,cx=r.right/2;
    auto action=emptyAction();
    if(r.bottom>u(320)+scopeHeight(h)) {
        int cy=mid-u(83);
        {
            Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush bg(rgb(highlight));Gdiplus::Pen line(rgb(border()),float(u(2)));
            g.DrawLine(&line,cx-u(80),cy,cx+u(80),cy);
            g.FillEllipse(&bg,cx-u(32),cy-u(32),u(64),u(64));
            for(int sign:{-1,1})g.DrawEllipse(&line,cx+sign*u(85)-u(5),cy-u(5),u(10),u(10));
        }
        glyph(dc,action==Empty::clear?QUERY:PICKER_PULLS,cx-u(16),cy-u(16),u(32),accent);
    }
    const wchar_t* title=!pullError.empty()?L"无法加载拉取请求":pullTask.valid()?L"正在连接 GitHub":
        action==Empty::clear?L"没有匹配的拉取请求":action==Empty::all?L"此分支暂无开放的拉取请求":L"暂无开放的拉取请求";
    label(dc,{u(12),mid-u(47),r.right-u(12),mid-u(21)},title,heading,ink,DT_CENTER);
    label(dc,{u(12),mid-u(21),r.right-u(12),mid},wide(repo),compactBold,accent,DT_CENTER);
}
void filterPulls(HWND h) {
    quick.hide();
    auto list=GetDlgItem(h,PICKER_LIST);
    hot=pressed=-1;
    send(h,PICKER_LIST,WM_SETREDRAW,FALSE);
    send(h,PICKER_LIST,LB_RESETCONTENT);headings.clear();
    std::vector<std::pair<int,int>> matches;
    std::wstring_view number=search.query;
    if(number.starts_with(L"#"))number.remove_prefix(1);
    bool numeric=!number.empty() && number.find_first_not_of(L"0123456789")==number.npos;
    for(int i=0;i<int(pulls.size());++i) {
        int score=pulls[i].rank(search,number,numeric);
        if(score)matches.emplace_back(score,i);
    }
    if(!search.query.empty())std::stable_sort(matches.begin(),matches.end(),[](auto a,auto b){return a.first>b.first;});
    int pos=0;
    for(auto [score,i]:matches) {
        auto& item=pulls[i];
        auto spoken=item.title+L"   "+item.byline;
        if(!item.routeHits.empty())spoken+=L"   "+item.route;
        auto at=send(h,PICKER_LIST,LB_ADDSTRING,0,(LPARAM)spoken.c_str());
        if(at<0)continue;
        send(h,PICKER_LIST,LB_SETITEMDATA,at,i);
        int height=px(h,47)+(item.routeHits.empty()?0:px(h,19));
        headings.emplace_back(at==0?wide(repo):L"");
        send(h,PICKER_LIST,LB_SETITEMHEIGHT,at,height+(at==0?headerHeight(h):0));
        if(item.data.value("number","")==pullSelection)pos=int(at);
    }
    bool any=!headings.empty(),busy=pullTask.valid();
    if(any)send(h,PICKER_LIST,LB_SETCURSEL,pos);
    send(h,PICKER_LIST,WM_SETREDRAW,TRUE);
    ShowWindow(list,any?SW_SHOWNA:SW_HIDE);
    InvalidateRect(list,nullptr,TRUE);
    pullActions(h);
    set(h,PICKER_ADD,busy && requestedPage==1?L"正在刷新…":L"刷新拉取请求 (F5)");
    set(h,PULL_MORE,busy?L"加载中…":!pullError.empty()?L"加载失败，重试":L"加载更多");
    ShowWindow(GetDlgItem(h,PULL_MORE),more?SW_SHOWNA:SW_HIDE);
    enabled(h,PULL_MORE,more && !busy);
    enabled(h,PICKER_ADD,!busy);enabled(h,IDOK,any);
    set(h,IDOK,L"查看详情…");
}
void loadPulls(HWND h,int page) {
    if(!pullTab || pullTask.valid())return;
    pullError.clear();
    rememberPull(h);
    if(!samePullTarget()) {
        pullError=L"请使用当前仓库的 OAuth 或 Token 账号";filterPulls(h);return;
    }
    if(!SetTimer(h,2,80,nullptr)){pullError=L"无法启动拉取请求加载";filterPulls(h);return;}
    requestedPage=page;
    if(page==1) {
        KillTimer(h,3);checks.reset();pulls.clear();loadedPage=0;more=false;pullCaption(h);
        // Keep the last successful association until a reply replaces it.
        // A failed refresh is not evidence that an open PR was closed.
    }
#ifdef MYGH_SCREEN_FIXTURE
    simulated=std::promise<Json>{};pullTask=simulated.get_future();
#else
    pullTask=::request(selected<0?Json::object():accounts.at(selected),pageRequest(page));
#endif
    filterPulls(h);
}
void pollPulls(HWND h) {
    if(!pullTask.valid() || pullTask.wait_for(0s)!=std::future_status::ready)return;
    KillTimer(h,2);
    auto result=pullTask.get();
    if(!samePullTarget()){EndDialog(h,IDCANCEL);return;}
    if(pullTab)rememberPull(h);
    if(!result.value("ok",false)) {
        pullError=wide(result.value("error","无法加载拉取请求"));
    } else {
        std::set<std::string> seen;
        for(const auto& row:pulls)seen.insert(row.data.value("number",""));
        for(auto& pr:result.at("pulls")) {
            auto id=pr.value("number","");
            if(!seen.insert(id).second)continue;
            auto title=wide(pr.value("title",""));
            auto created=pr.value("createdAt",-1LL);
            auto date=created<0?wide(pr.value("date","")):relativeTimestamp(created,std::time(nullptr));
            auto detail=L"#"+wide(id)+L"  ·  "+wide(pr.value("author",""));
            if(!date.empty())detail+=L"  ·  "+date;
            if(pr.value("draft",false))detail+=L"  ·  草稿";
            if(!scopeRef.empty())detail+=L"  →  "+wide(pr.value("base",""));
            auto head=wide(pr.value("head","")),base=wide(pr.value("base",""));
            auto author=ChangeList::fold(wide(pr.value("author","")));
            pulls.push_back({std::move(pr),title,detail,ChangeList::fold(title),author,
                ChangeList::fold(head),ChangeList::fold(base),head+L"  →  "+base});
        }
        loadedPage=requestedPage;
        more=result.value("more",false);
        branchPulls.record(GetParent(h),scopeRef,pulls,checks.values);
        if(foldout.branch)InvalidateRect(foldout.branch,nullptr,FALSE);
        if(!pullTab)InvalidateRect(GetDlgItem(h,PICKER_LIST),nullptr,FALSE);
        pullCaption(h);
    }
    if(pullTab){filterPulls(h);startChecks(h);}
}
void scopePulls(HWND h,std::string ref) {
    if(!tabs() || !samePullTarget())return;
    // Retire the old future before installing a new branch filter. Late
    // replies are drained by the main window and cannot populate this tab.
    KillTimer(h,2);KillTimer(h,3);
    if(pullTask.valid())jobs.push_back({0,std::move(pullTask)});
    checks.reset();quick.hide();scopeRef=std::move(ref);
    pullQuery.clear();pullSelection.clear();pulls.clear();loadedPage=0;more=false;
    if(!pullTab){switchTab(h,true);return;}
    settingQuery=true;set(h,QUERY,L"");settingQuery=false;search.query.clear();
    layout(h);loadPulls(h,1);SetFocus(GetDlgItem(h,QUERY));
}
void switchTab(HWND h,bool showPulls) {
    if(!tabs() || pullTab==showPulls)return;
    if(pullTab){pullQuery=text(h,QUERY);rememberPull(h);}
    else {branchQuery=text(h,QUERY);branchSelection=selectedRow(h);}
    quick.hide();repoTips.clear();pullTab=showPulls;
    CheckRadioButton(h,PICKER_BRANCHES,PICKER_PULLS,pullTab?PICKER_PULLS:PICKER_BRANCHES);
    settingQuery=true;set(h,QUERY,pullTab?pullQuery:branchQuery);settingQuery=false;
    send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)(pullTab?L"筛选标题、编号、作者或分支":L"筛选分支"));
    layout(h);
    if(pullTab) {
        search.query=ChangeList::fold(pullQuery);
        if(!loadedPage && !pullTask.valid())loadPulls(h,1);else filterPulls(h);
        startChecks(h);
    } else {
        set(h,PICKER_ADD,L"新建分支…");enabled(h,PICKER_ADD,canCreate());
        set(h,PICKER_EXTRA,L"选择分支合并到 "+wide(desktop.version.value("branch",""))+L"…");
        enabled(h,PICKER_EXTRA,canCreate() && (desktop.branches.size()>1 || !desktop.trackingNames.empty()));
        filter(h);
        if(branchSelection>=0)for(int i=0;i<int(headings.size());++i)
            if(send(h,PICKER_LIST,LB_GETITEMDATA,i)==branchSelection){send(h,PICKER_LIST,LB_SETCURSEL,i);break;}
    }
    SetFocus(GetDlgItem(h,QUERY));send(h,QUERY,EM_SETSEL,0,-1);
    InvalidateRect(h,nullptr,TRUE);
}
void drawPull(HWND h,const DRAWITEMSTRUCT& d,RECT r) const {
    const auto& row=pulls[d.itemData];
    auto dc=d.hDC;
    bool picked=(d.itemState&ODS_SELECTED)!=0,active=picked && GetFocus()==d.hwndItem;
    auto u=[&](int n){return px(h,n);};
    fill(dc,r,active?blue:picked?highlight:int(d.itemID)==hot?canvas:surface);
    int mid=r.top+u(23);
    bool draft=row.data.value("draft",false);
    auto color=active?white:draft?muted:dark?RGB(63,185,80):RGB(26,127,55);
    glyph(dc,draft?draftPullGlyph:PICKER_PULLS,u(11),r.top+u(5),u(16),color);
    auto sha=row.data.value("sha","");
    if(checks.values.contains(sha))
        checkIcon(dc,r.right-u(26),mid-u(8),u(16),checks.values.at(sha).value("state",""),active);
    r.left+=u(36);r.right-=u(34);
    drawHits(dc,{r.left,r.top+u(3),r.right,mid},row.title,compactBold,active?white:ink,active,row.titleHits);
    drawHits(dc,{r.left,mid,r.right,r.top+u(44)},row.byline,compactFont,active?white:muted,active,row.detailHits);
    if(!row.routeHits.empty())
        drawHits(dc,{r.left,r.top+u(44),r.right,r.bottom-u(3)},row.route,compactFont,active?white:muted,active,row.routeHits);
}
