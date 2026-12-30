// A local reopen is not an online account navigation. Read the repository
// first, then register its path under the confirmed owner before changing UI.
struct RepositoryAccountChange {
    std::string from,to;
    int index;
    bool created;
    Json reviewed;
    bool worktree=false;
    std::string listedSource;
    bool matches() const {
        return recentOwner()==from && (listedSource.empty() || repoLibrary.contains(listedSource)) &&
            index>=-1 && index<int(accounts.size()) && profileId(index)==to;
    }
    static Json snapshot(const Json& version,const Json& origin,const std::string& author,
                         const std::string& email,const Json& policy) {
        return {{"version",version},{"repo",origin.value("repo","")},{"author",author},{"email",email},{"signing",policy}};
    }
    bool apply(HWND h,const std::string& path,const Json& result,std::wstring& notice) const {
        auto fail=[&](const std::wstring& reason) {
            set(h,STATUS,created?L"已创建 "+wide(path)+L"，未切换账号。"+reason:reason);
            return false;
        };
        if(!matches())
            return fail(L"账号列表已变化，请重新选择档案。");
        if(!result.value("ok",false))return fail(wide(result.value("error","无法打开工作区，请检查路径。")));
        if(result.value("missing",false) || !result.contains("version"))return fail(L"找不到仓库，请刷新后重新选择目录。");
        auto origin=result.value("origin",Json::object());
        if((worktree || !created) && (result.value("mergeState",Json(nullptr)).is_object() ||
            snapshot(worktree?Json(nullptr):result.at("version"),origin,result.value("author",""),result.value("email",""),
                result.value("signingPolicy",Json::object()))!=reviewed))
            return fail(L"分支、暂存区或 Git 配置已变化，请刷新后再切换账号。");
        repositories::Library next;
        try {
            next=repositories::Library::update(recentFolder(),to,[&](auto& list){
                if(worktree && !created && !list.contains(path))throw std::runtime_error("工作树登记已移除");
                list.remember(path,origin,created && !worktree);
            });
        } catch(...) {
            return fail(L"无法保存目标档案的仓库列表，已保留当前账号。");
        }
        remember(h);
        ++generation;
        clearBranchPulls();
        selected=index;
        repoLibrary=std::move(next);
        // Do not replay the previous user's online tab or launch a request
        // while changing local identity. The workbench restores it on demand.
        localMode=true;
        nav=WORKBENCH;
        history.clear();
        set(h,QUERY,L"");
        auto opened=L"已用 "+profileTitle(index)+L" 打开    ·    "+wide(path);
        notice=worktree && created && !notice.empty()?notice+L"    ·    "+opened:opened;
        return true;
    }
};
