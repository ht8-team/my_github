// Only the UI thread owns this controller. The worker sees a fixed GitJob
// and publishes counters through Transfer, never through a window handle.
struct FetchProgress {
    using Phase=mygh::Transfer::FetchPhase;
    std::unique_ptr<GitJob> job;
    std::string owner,previousTarget,previousTip;
    bool retired=false;
    using Target=std::tuple<std::string,std::string,std::string>;
    std::map<Target,ULONGLONG> nextAttempt;
    static constexpr ULONGLONG interval=60*60*1000;
    bool automatic() const {return job && job->query.contains("scheduledCheckout");}
    int percent=-1;
    std::wstring title,detail;
    bool visible() const {return job && !retired;}
    bool current() const;
    void begin(HWND h,const GitJob& source);
    void poll(HWND h);
    void update(HWND h);
    void controls(HWND h) const;
    void stop(HWND h);
    void draw(HWND h,HDC dc,RECT r,int id,bool hit,bool hot,bool disabled) const;
    void shutdown() {
        if(!job)return;
        job->progress.stopFetch();
        if(job->task.valid())job->task.wait();
        job.reset();
    }
#ifdef MYGH_SCREEN_FIXTURE
    bool simulate=false;
    std::promise<Json> response;
#endif
} fetching;

// Keep only display text and the local context for validating an action.
// In particular, never retain the completed job or its account credentials.
struct FetchNotice {
    std::string folder,owner,repo,branch,target,tip;
    std::wstring title,detail;
    int action=0,help=0;
    bool visible() const {return localMode && action!=0;}
    bool incoming() const {return action==SYNC_INCOMING;}
    bool current() const;
    void show(HWND h,const Json& result,bool changed);
    void clear(HWND h) {
        if(!action)return;
        *this=FetchNotice{};
        set(h,FETCH_NOTICE,L"");
    }
    void dismiss(HWND h,bool focus=false);
    void invoke(HWND h,int id);
    void draw(HWND h,const DRAWITEMSTRUCT& d,bool hot,bool hit,bool disabled) const;
    COLORREF background() const;
    static bool button(int id){return id==FETCH_HELP || id==FETCH_ACTION || id==FETCH_DISMISS;}
} fetchNotice;
