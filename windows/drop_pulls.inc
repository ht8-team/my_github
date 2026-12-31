// Requests are scoped to one drag. A late response is discarded if the
// profile, contribution target, worktree or revision changed under the panel.
bool HistoryDrag::PullTab::current() const {
    return !repo.empty() && path==desktop.path && version==desktop.version &&
        repo==desktop.contributionRepo() && parent==desktop.forkParent() &&
        (selected<0?account.empty():!accounts.at(selected).contains("sshRepo") &&
            account==accounts.at(selected).value("id",""));
}
void HistoryDrag::PullTab::load() {
    if(task.valid() || !current() || (page && !more))return;
    error.clear();
    if(jobs.size()>=6){error=L"请求较多，请稍后重试";return;}
#ifdef MYGH_SCREEN_FIXTURE
    simulated=std::promise<Json>{};task=simulated.get_future();
#else
    task=::request(selected<0?Json::object():accounts.at(selected),
        {{"op","reviewPulls"},{"repo",repo},{"page",page+1}});
#endif
}
bool HistoryDrag::PullTab::poll() {
    if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return false;
    auto result=task.get();
    if(!current())return false;
    if(!result.value("ok",false)) {
        error=wide(result.value("error","无法读取拉取请求"));return true;
    }
    std::set<std::string> seen;
    for(const auto& row:items)seen.insert(row.value("number",""));
    for(auto& row:result.at("pulls"))
        if(seen.insert(row.value("number","")).second)items.push_back(std::move(row));
    ++page;more=result.value("more",false);
    return true;
}
bool HistoryDrag::pickPull(HWND h,const Json& pr,Json& q,bool changeBranch) {
    if(pr.at("sha")==desktop.version.at("head"))return false;
    GitJob identity;
    if(selected>=0)identity.account=accounts.at(selected);
    PullChecks checks;
    PullReview form{pr,desktop.contributionRepo(),{},identity.account.value("id",""),identity.route(),&checks};
    form.pickCount=q.contains("picks")?q.at("picks").size():1;
    Json base;
    if(!fetchReviewedPull(h,form,base))return false;
    q["pullBase"]=std::move(base);
    q["target"]=form.name;q["targetHead"]=pr.at("sha");q["switch"]=changeBranch;
    if(!desktop.branchTips.contains(form.name))q["createBase"]="";
    return true;
}
int HistoryDrag::rowsTop(HWND h) const {
    return px(h,46)+(offerNew && !pulls.active?rowHeight(h):0);
}
int HistoryDrag::rowHeight(HWND h) const {return px(h,pulls.active?46:34);}
void HistoryDrag::resizePanel(HWND h) {
    RECT area{},bounds{};
    GetClientRect(h,&area);GetWindowRect(panel,&bounds);
    POINT start{bounds.left,bounds.top};ScreenToClient(h,&start);
    int room=area.bottom-start.y-px(h,32)-rowsTop(h)-px(h,36);
    int available=std::clamp(room/rowHeight(h),1,pulls.active?8:10);
    visible=std::min(available,int(targets().size()));
    top=std::clamp(top,0,int(targets().size())-visible);
    int slots=visible || (offerNew && !pulls.active)?visible:std::min(available,3);
    SetWindowPos(panel,HWND_TOP,0,0,bounds.right-bounds.left,rowsTop(h)+slots*rowHeight(h)+px(h,36),
        SWP_NOACTIVATE|SWP_NOMOVE|SWP_SHOWWINDOW);
    InvalidateRect(panel,nullptr,FALSE);
}
