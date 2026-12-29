// Only the UI thread owns this controller. The worker sees a fixed GitJob
// and publishes counters through Transfer, never through a window handle.
struct FetchProgress {
    using Phase=mygh::Transfer::FetchPhase;
    std::unique_ptr<GitJob> job;
    std::string owner;
    bool retired=false;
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
