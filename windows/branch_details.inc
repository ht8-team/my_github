// Shared read slot, private popup cache. Only the UI thread handles tickets,
// selection and timers. A closed picker never waits on the commit graph.
static constexpr UINT detailTimer=6;
inline static std::future<Json> detailRead;
inline static uint64_t detailSerial=0;
std::optional<BranchTarget> detailScope;
std::map<int,Json> detailCache;
int detailPending=-1,detailWanted=-1;
uint64_t detailTicket=0;
ULONGLONG detailDue=0;

void showBranchDetails(HWND h,int index,int row,RECT rect,bool keys) {
    if(!detailScope || !detailScope->matches()){repoTips.clear();return;}
    auto target=branchTarget(index);
    if(!target.matches()){repoTips.clear();return;}
    auto sha=target.tip();
    const auto& item=items.at(index);
    auto& card=repoTips;
    card.begin(entries.at(index),target.current(),BRANCH_PICK,L"当前分支");
    if(target.tracking)card.add(BRANCH_MERGE,L"来源",L"远程跟踪分支    ·    origin",muted);
    else if(desktop.originBranches.contains(target.name))
        card.add(BRANCH_MERGE,L"跟踪",L"origin/"+wide(desktop.originBranches.value(target.name,"")),ink);
    else card.add(BRANCH_PICK,L"来源",L"本地分支",muted);
    if(!sha.empty())card.add(LOG_COPY,L"提交",wide(sha.substr(0,12)),ink);
    const auto found=detailCache.find(index);
    const auto* data=found==detailCache.end()?nullptr:&found->second;
    bool ready=data && data->value("ok",false) && data->value("sha","")==sha;
    if(ready)card.add(ACCOUNTS,L"作者",wide(data->value("author","")),ink);
    if(ready)card.add(LOCAL_HISTORY,L"时间",commitTime(*data),ink);
    else if(desktop.tipDates.contains(sha))
        card.add(LOCAL_HISTORY,L"时间",commitTime(Json{{"time",desktop.tipDates.at(sha)}}),ink);
    if(ready) {
        auto title=wide(data->value("title",""));
        if(title.size()>120){title.resize(IS_HIGH_SURROGATE(title[119])?119:120);title+=L"…";}
        card.add(SUMMARY_HINT,L"摘要",title,ink);
        if(!target.current()) {
            auto a=data->value("ahead",size_t{}),b=data->value("behind",size_t{});
            card.add(RELOAD,L"独有",a || b?L"当前 "+displayCount(a)+L" 个    ·    所选 "+displayCount(b)+L" 个":L"两端提交一致",accent);
        }
    } else if(data || sha.empty() || detailScope->version.value("head","").empty()) {
        card.add(FETCH_NOTICE,L"状态",data?L"读取失败，请刷新仓库":L"暂无可比较的提交",card.warning());
    } else {
        if(detailWanted!=index)detailDue=GetTickCount64()+90;
        detailWanted=index;
        if(SetTimer(h,detailTimer,40,nullptr))card.add(RELOAD,L"状态",L"正在读取提交…",muted);
        else card.add(FETCH_NOTICE,L"状态",L"暂时无法读取提交",card.warning());
    }
    if(auto pr=pullBadge(index)) {
        auto caption=pr->caption();
        if(!pr->state.empty())caption+=L"    ·    "+checkLabel(pr->state);
        card.add(PICKER_PULLS,L"请求",caption,accent);
    }
    if(!item.worktreePath.empty())card.add(WORKTREE_PICK,L"目录",item.worktreePath,ink);
    if(item.unavailable)card.add(FETCH_NOTICE,L"状态",item.description,card.warning());
    if(target.allows(BRANCH_COMPARE_LOCAL))card.add(BRANCH_MERGE,L"比较",L"Ctrl+Shift+B",muted);
    card.present(h,row,rect,keys);
}
void pollBranchDetails(HWND h) {
    auto& card=repoTips;
    if(!branchPanel() || !card.visible || !detailScope || !detailScope->matches()) {
        if(branchPanel() && card.visible)card.clear();
        KillTimer(h,detailTimer);return;
    }
    int index=int(send(h,PICKER_LIST,LB_GETITEMDATA,card.index));
    if(index!=detailWanted || size_t(index)>=entries.size() || detailCache.contains(index)) {
        KillTimer(h,detailTimer);return;
    }
    if(detailRead.valid()) {
        if(detailRead.wait_for(0s)!=std::future_status::ready)return;
        Json result;
        try {result=detailRead.get();} catch(...) {result={{"ok",false}};}
        if(detailTicket==detailSerial && detailPending>=0)
            detailCache[detailPending]=std::move(result);
        detailPending=-1;
    }
    if(!detailCache.contains(index)) {
        if(GetTickCount64()<detailDue)return;
        auto target=branchTarget(index);
        if(!target.matches()){card.clear();KillTimer(h,detailTimer);return;}
        Json request={{"op","branchDetails"},{"branch",target.version.at("branch")},{"head",target.version.at("head")},
            {"compare",target.name},{"compareRemote",target.tracking},{"expectedCompareHead",target.tip()}};
        detailTicket=++detailSerial;detailPending=index;
        try {
            detailRead=std::async(std::launch::async,[path=target.folder,q=std::move(request)]{return mygh::local(path,q);});
            return;
        } catch(...) {detailCache[index]={{"ok",false}};detailPending=-1;}
    }
    KillTimer(h,detailTimer);
    describeRepository(h,card.index,card.keyboard);
}
