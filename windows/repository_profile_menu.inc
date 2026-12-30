// A popup can pump messages while it is open. Bind its rows to the exact
// directory and profile, never to a display label or a filtered list offset.
struct RepositoryProfile {
    static std::wstring route(int index) {
        if(index<0)return L"未选择登录账号";
        const auto& profile=accounts.at(index);
        auto via=routeName(profile);
        return profile.contains("sshRepo")?L"SSH 只读    ·    "+via:via;
    }
    int index;
    std::string folder,owner=recentOwner(),id=profileId(index);
    std::wstring title=profileTitle(index),via=route(index);
    unsigned opened=generation,revision=desktop.revision;
    bool matches(const std::string& path) const {
        bool active=localMode && path==desktop.path;
        return path==folder && generation==opened && revision==desktop.revision &&
            (active || repoLibrary.contains(path)) && owner==recentOwner() &&
            canSwitchRepositoryAccount(!active) && index!=selected &&
            index>=-1 && index<int(accounts.size()) && id==profileId(index) &&
            title==profileTitle(index) && via==route(index);
    }
};
struct RepositoryMenu {
    explicit RepositoryMenu(std::string folder):path(std::move(folder)) {}
    const std::string path;
    static constexpr int first=31000,limit=12;
    std::map<int,RepositoryProfile> profiles;
    HMENU build(bool toolbar=false,bool unavailable=false);
    void appendProfiles(HMENU menu,bool active,bool unavailable) {
        bool allow=!unavailable && canSwitchRepositoryAccount(!active);
        auto label=active?L"切换仓库账号":L"使用其他账号打开";
        // The generic command can wait for a running diff. It does not carry
        // a profile choice to a potentially different workspace.
        auto sub=allow && !desktop.task.valid()?CreatePopupMenu():nullptr;
        if(sub) {
            int next=first;
            auto add=[&](int index) {
                RepositoryProfile profile{index,path};
                bool current=index==selected;
                auto caption=menuText(profile.title);
                std::replace_if(caption.begin(),caption.end(),[](wchar_t c){return c<32;},L' ');
                caption+=current?L"    当前":L"…";
                if(index>=0)caption+=L"\t"+menuText(profile.via);
                int command=next++;
                if(AppendMenuW(sub,MF_STRING|(current?MF_GRAYED|MF_CHECKED:0),command,caption.c_str()) && !current)
                    profiles.emplace(command,std::move(profile));
            };
            add(selected);
            AppendMenuW(sub,MF_SEPARATOR,0,nullptr);
            for(int i=0;i<int(accounts.size()) && profiles.size()<limit;++i)
                if(i!=selected)add(i);
            if(selected>=0)add(-1);
            AppendMenuW(sub,MF_SEPARATOR,0,nullptr);
            AppendMenuW(sub,MF_STRING,REPO_ACCOUNT,L"搜索全部档案…\tCtrl+Shift+K");
            if(AppendMenuW(menu,MF_POPUP,UINT_PTR(sub),label))return;
            DestroyMenu(sub);profiles.clear();
        }
        AppendMenuW(menu,MF_STRING|(allow?0:MF_GRAYED),REPO_ACCOUNT,(std::wstring(label)+L"…\tCtrl+Shift+K").c_str());
    }
};
