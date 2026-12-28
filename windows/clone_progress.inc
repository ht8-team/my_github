// The transfer owns a snapshot of the chosen profile. While it is active we
// leave the old controls, document, selections and drafts intact underneath.
struct CloneProgress {
    std::unique_ptr<GitJob> job;
    int profile=-1;
    bool closing=false;
    HWND focus=nullptr;
    std::wstring message;
    int percent=-1;
    bool failed() const {return job && !job->task.valid() && !job->result.value("ok",false);}
    void begin(HWND h,const GitJob& source,int owner);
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
