// A worker publishes only a coherent snapshot of the current checkout.
// The UI owns the branch name, all HWNDs and the follow-up status read.
struct BranchProgress {
    using Phase=mygh::CheckoutPhase;
    struct Snapshot {
        Phase phase=Phase::Checking;
        size_t done=0,total=0;
        bool started=false;
    };
    struct Feed {
        std::mutex guard;
        Snapshot latest;
    };
    std::shared_ptr<Feed> feed;
    std::wstring target,title,original;
    std::string expected;
    int percent=-1;
    size_t lastDone=0,lastTotal=0;
    bool tracking=false;
    bool commit=false,refreshing=false,successful=false,restoreFocus=false;
    BOOL animate=TRUE;
#ifdef MYGH_SCREEN_FIXTURE
    mygh::CheckoutProgress probe;
#endif
    bool visible() const {return localMode && feed && !title.empty();}
    mygh::CheckoutProgress begin(HWND h,const Json& request);
    void tick(HWND h);
    void complete(HWND h,Json& result,std::wstring& notice);
    void clear(HWND h,bool restore);
    void focus(HWND h);
    void hover(HWND h,UINT msg,WPARAM w,LPARAM l);
    void draw(HWND h,HDC dc,RECT r) const;
} branchProgress;
