// All positions use the visible history order (newest first). A slot is
// between rows and a target is the row itself. Never infer one from the other.
struct HistoryDrag {
    enum Mode {Idle,Pressed,Dragging,Keyboard} mode=Idle;
    std::set<int> source;
    int slot=-1,target=-1,pressed=-1;
    POINT down{},pointer{};
    unsigned opened=0;
    std::wstring status;
    bool active() const {return mode==Dragging || mode==Keyboard;}
    bool allowed() const {
        return localMode && localLog && !localView.detached && !localView.comparing() &&
            !localView.choosing && localView.amendSha.empty() && localView.undo.is_object() && rows.size()>1;
    }
    HWND panel=nullptr;
    Json destinations;
    struct PullTab {
        std::string repo,account,path;
        Json parent,version,items=Json::array();
        std::future<Json> task;
#ifdef MYGH_SCREEN_FIXTURE
        std::promise<Json> simulated;
#endif
        bool active=false,more=false;
        int page=0;
        std::wstring error;
        bool current() const;
        void load();
        bool poll();
    } pulls;
    const Json& targets() const {return pulls.active?pulls.items:destinations;}
    // Creating a branch is a pinned command, never a synthetic Git ref.
    bool offerNew=false,overNew=false;
    int rowsTop(HWND h) const;
    int rowHeight(HWND h) const;
    void resizePanel(HWND h);
    bool pickPull(HWND h,const Json& pr,Json& q,bool changeBranch);
    int over=-1,top=0,visible=0,wheel=0;
    bool canPick() const;
    bool draggable() const {return allowed() || (mode!=Keyboard && canPick());}
    std::wstring hint() const;
    void drawPanel(HWND h,const DRAWITEMSTRUCT& d) const;
    void closePanel() {
        if(auto old=std::exchange(panel,nullptr)) {
            if(auto button=GetDlgItem(GetParent(old),BRANCH_PICK))InvalidateRect(button,nullptr,FALSE);
            DestroyWindow(old);
        }
        if(pulls.task.valid())jobs.push_back({0,std::move(pulls.task)});
        pulls=PullTab{};
        offerNew=overNew=false;destinations=nullptr;over=-1;top=visible=wheel=0;
    }
    bool hoverBranch(HWND h,POINT pt);
    void scrollPanel(HWND h,int delta);
    void cancel(HWND h) {
        if(mode==Idle)return;
        auto item=GetDlgItem(h,ITEMS);
        bool mouse=mode!=Keyboard;
        bool show=active() && opened==generation;
        mode=Idle;slot=target=pressed=-1;source.clear();
        closePanel();
        if(mouse && item) {
            KillTimer(item,47);
            if(GetCapture()==item)ReleaseCapture();
        }
        if(show)set(h,STATUS,status);
        if(item)InvalidateRect(item,nullptr,FALSE);
    }
    void begin(HWND h,int index,bool keys);
    void move(HWND h,POINT pt);
    void keyMove(HWND h,int key);
    void finish(HWND h);
    bool input(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l);
} historyDrag;
