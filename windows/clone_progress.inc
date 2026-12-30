// Recovery is bound to the recorded origin, never a fork's contribution target.
struct CloneRecovery {
    std::string owner,original,repo;
    static std::optional<CloneRecovery> capture(const std::string& path) {
        auto it=repoLibrary.origins.find(path);
        if(it==repoLibrary.origins.end() || !repoLibrary.contains(path) ||
           (selected>=0 && accounts.at(selected).contains("sshRepo")))return std::nullopt;
        try {
            if(mygh::githubRepository(it->second)==it->second)return CloneRecovery{recentOwner(),path,it->second};
        } catch(const std::runtime_error&) {}
        return std::nullopt;
    }
    bool matches(const repositories::Library& library,const std::string& target) const {
        return owner==recentOwner() && library.canReclone(original,target,repo);
    }
    bool accepts(const GitJob& job) const {
        return !job.path.empty() && job.query.value("op","")=="clone" && job.query.value("repo","")==repo &&
            matches(repoLibrary,job.path) &&
            (selected<0?job.account.empty():accounts.at(selected)==job.account);
    }
};

// The transfer owns a snapshot of the chosen profile. While it is active we
// leave the old controls, document, selections and drafts intact underneath.
struct CloneProgress {
    std::unique_ptr<GitJob> job;
    int profile=-1;
    std::optional<CloneRecovery> recovery;
    bool closing=false;
    HWND focus=nullptr;
    std::wstring message;
    int percent=-1;
    bool failed() const {return job && !job->task.valid() && !job->result.value("ok",false);}
    void begin(HWND h,const GitJob& source,int owner,std::optional<CloneRecovery> repair=std::nullopt);
    void launch(HWND h);
    void update(HWND h);
    void poll(HWND h);
    void stop(HWND h,bool close);
    void finish(HWND h,bool success);
    void layout(HWND h) const;
    void draw(HWND h,HDC dc,RECT rect) const;
#ifdef MYGH_SCREEN_FIXTURE
    bool simulate=false;
    std::promise<Json> response;
#endif
} cloning;
