// One cache per picker, bound to its immutable repository and profile ID.
// The detail dialog may keep polling the same request after the picker closes.
struct PullChecks {
    Json values=Json::object();
    std::vector<std::string> running;
    std::future<Json> task;
#ifdef MYGH_SCREEN_FIXTURE
    std::promise<Json> simulated;
#endif
    void reset() {
        if(task.valid())jobs.push_back({0,std::move(task)});
        values.clear();running.clear();
    }
    ~PullChecks(){reset();}
    Json get(const Json& pr) const {
        auto sha=pr.value("sha","");
        if(values.contains(sha))return values.at(sha);
        return {{"state",selected<0?"anonymous":"loading"}};
    }
    bool poll() {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return false;
        auto reply=task.get();
        for(auto& sha:running) {
            if(reply.value("ok",false) && reply.at("checks").contains(sha))values[sha]=std::move(reply["checks"][sha]);
            else values[sha]={{"state","unknown"}};
        }
        running.clear();return true;
    }
    bool canStart(const std::string& repo,const std::string& id) const {
        return !task.valid() && selected>=0 && !id.empty() && accounts.at(selected).value("id","")==id &&
               desktop.contributionRepo()==repo;
    }
    void start(const std::string& repo) {
        if(running.empty())return;
#ifdef MYGH_SCREEN_FIXTURE
        simulated=std::promise<Json>{};task=simulated.get_future();
#else
        task=::request(accounts.at(selected),{{"op","reviewChecks"},{"repo",repo},{"shas",running}});
#endif
    }
    void ensure(const Json& pr,const std::string& repo,const std::string& id) {
        auto sha=pr.at("sha").get<std::string>();
        if(task.valid() || values.contains(sha) || id.empty())return;
        if(!canStart(repo,id)){values[sha]={{"state","unknown"}};return;}
        running.push_back(sha);
        start(repo);
    }
    template<class Rows>
    void queue(const Rows& rows,const std::string& repo,const std::string& id) {
        if(!canStart(repo,id))return;
        std::set<std::string> seen;
        for(const auto& row:rows) {
            auto sha=row.data.value("sha","");
            if(!values.contains(sha) && seen.insert(sha).second)running.push_back(sha);
            if(running.size()==30)break;
        }
        start(repo);
    }
};
std::wstring checkLabel(const std::string& state) {
    if(state=="success")return L"通过";
    if(state=="failure")return L"失败";
    if(state=="pending")return L"进行中";
    if(state=="neutral")return L"跳过或中性";
    if(state=="attention")return L"需要处理";
    if(state=="cancelled")return L"已取消";
    if(state=="none")return L"暂无检查";
    if(state=="anonymous")return L"登录后可查看检查";
    if(state=="loading")return L"正在读取检查…";
    return L"检查状态不可用";
}
std::wstring checkSummary(const Json& checks) {
    int n=checks.value("total",0);
    return (n?std::to_wstring(n)+L" 项检查  ·  ":std::wstring())+checkLabel(checks.value("state",""));
}
void checkIcon(HDC dc,int x,int y,int size,const std::string& state,bool selectedRow=false,bool onToolbar=false) {
    if(state=="none" || state=="anonymous" || state=="loading")return;
    bool dim=dark || onToolbar;
    auto color=selectedRow?white:state=="success"?(dim?RGB(63,185,80):RGB(26,127,55)):
        state=="failure"?(dim?RGB(248,81,73):RGB(207,34,46)):
        (state=="pending" || state=="attention")?(dim?RGB(227,179,65):RGB(174,115,0)):onToolbar?RGB(204,216,229):muted;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.TranslateTransform(float(x),float(y));g.ScaleTransform(size/16.f,size/16.f);
    Gdiplus::Pen pen(rgb(color),1.9f);pen.SetStartCap(Gdiplus::LineCapRound);pen.SetEndCap(Gdiplus::LineCapRound);
    Gdiplus::SolidBrush brush(rgb(color));
    if(state=="success"){g.DrawLine(&pen,2,8,6,12);g.DrawLine(&pen,6,12,14,4);}
    else if(state=="failure"){g.DrawLine(&pen,3,3,13,13);g.DrawLine(&pen,13,3,3,13);}
    else if(state=="pending")g.FillEllipse(&brush,3,3,10,10);
    else if(state=="neutral")g.FillRectangle(&brush,4,4,8,8);
    else if(state=="attention"){g.DrawLine(&pen,8,2,8,9);g.FillEllipse(&brush,7,12,2,2);}
    else {
        g.DrawEllipse(&pen,2,2,12,12);
        if(state=="cancelled")g.DrawLine(&pen,4,12,12,4);
        else g.DrawLine(&pen,5,8,11,8);
    }
}
