// An explicit lookup is the only settings action that contacts GitHub.
// The repository config and the per-profile contribution target are separate.
struct ForkSettings {
    std::string path,source,account=settingsOwner();
    Json saved,draft,candidate;
    void bind(const std::string& folder,const std::string& repo) {
        path=folder;source=repo;
        saved=draft=candidate=repoLibrary.parent(path,source);
    }
    std::future<Json> lookup;
#ifdef MYGH_SCREEN_FIXTURE
    std::promise<Json> simulated;
#endif
    std::wstring message;
    bool available() const {return account==settingsOwner() && !source.empty() && repoLibrary.contains(path) &&
        repoLibrary.origins.contains(path) && repoLibrary.origins.at(path)==source;}
    bool dirty() const {return saved!=draft;}
    void check(HWND h) {
        if(lookup.valid() || !available() || !IsWindowEnabled(GetDlgItem(h,FORK_CHECK)))return;
        message.clear();
#ifdef MYGH_SCREEN_FIXTURE
        simulated=std::promise<Json>{};lookup=simulated.get_future();
#else
        lookup=request(selected<0?Json::object():accounts.at(selected),{{"op","forkInfo"},{"repo",source}});
#endif
    }
    bool poll() {
        if(!lookup.valid() || lookup.wait_for(0s)!=std::future_status::ready)return false;
        auto result=lookup.get();
        if(!result.value("ok",false))message=wide(result.value("error","无法核对 Fork，请稍后重试"));
        else {
            candidate=result.at("parent");
            if(candidate.is_null())message=L"GitHub 未返回 Fork 关系。请选择当前仓库。";
            else if(draft.is_object() && draft!=candidate)message=L"上游信息已变化，请重新选择贡献目标。";
            else message=L"上游默认分支    ·    "+wide(candidate.value("branch",""));
        }
        return true;
    }
    void displayPage(HWND h,bool changingOrigin) const {
        GitJob profile;
        if(selected>=0)profile.account=accounts.at(selected);
        bool ready=available() && !changingOrigin && !lookup.valid();
        bool ssh=profile.account.contains("sshRepo");
        set(h,FORK_ROUTE,profile.route());
        set(h,FORK_CHECK,lookup.valid()?L"正在检查…":candidate.is_object()?L"重新检查":L"检查 Fork");
        enabled(h,FORK_CHECK,ready && !ssh);
        set(h,FORK_SELF,L"使用当前仓库    ·    "+wide(source));
        set(h,FORK_PARENT,candidate.is_object()?L"向上游贡献    ·    "+wide(candidate.value("repo","")):L"向上游仓库贡献");
        enabled(h,FORK_SELF,ready);enabled(h,FORK_PARENT,ready && candidate.is_object());
        bool stale=draft.is_object() && candidate!=draft;
        CheckRadioButton(h,FORK_SELF,FORK_PARENT,stale?0:draft.is_object()?FORK_PARENT:FORK_SELF);
        auto status=changingOrigin?L"保存新地址后，请重新打开设置并检查 Fork。":
            lookup.valid()?L"正在向 GitHub 核对直接上游仓库…":
            ssh?L"检查 Fork 需要使用 OAuth 或 Token 账号。":
            !message.empty()?message:!candidate.is_object()?L"点击「检查 Fork」获取上游仓库。":
            L"已保存的上游默认分支    ·    "+wide(candidate.value("branch",""));
        set(h,FORK_STATUS,status);
        auto target=draft.is_object()?draft.value("repo",""):source;
        set(h,FORK_EFFECT,stale?L"请选择要使用的仓库。":L"查看仓库、新建议题和拉取请求将使用\r\n"+wide(target));
        set(h,INFO,L"仅对当前账号生效。抓取、拉取和推送仍使用 origin。");
    }
};
