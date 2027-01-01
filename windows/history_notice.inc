// A banner is transient. Keep the last pick receipt for the branch menu
// until its checkout, account or either participating branch changes.
struct HistoryNotice {
    // Keep the real branch names separate, including when one name is a
    // substring of the other (main and origin/main).
    struct Caption {
        std::wstring lead,first,join,second,tail;
        std::wstring text() const {return lead+first+join+second+tail;}
        void draw(HWND h,HDC dc,RECT r) const;
    } caption;
    std::string folder,owner,branch,head;
    Json checkout,pick;
    std::wstring title,detail;
    int action=0;
    ULONGLONG deadline=0;
    bool pending=false;
    bool visible() const {return localMode && deadline!=0;}
    static bool button(int id){return id==HISTORY_UNDO || id==HISTORY_DISMISS;}
    bool current() const;
    bool canUndo(int command) const;
    bool hasDraft(HWND h) const;
    void stage(HWND h,const std::string& op,const Json& result);
    void upToDate(HWND h,const Json& result);
    void publish(HWND h);
    void sync(HWND h);
    void dismiss(HWND h);
    void tick(HWND h,ULONGLONG now);
    void invoke(HWND h,int id);
    void draw(HWND h,const DRAWITEMSTRUCT& d,bool hot,bool hit,bool disabled) const;
} historyNotice;

// This notice belongs to the current index, not to a completed operation.
// Filtering the change list or closing the overview cannot dismiss it.
struct ConflictNotice {
    HistoryNotice::Caption caption;
    bool active() const {return localView.canContinue() && localView.remaining()>0;}
    void sync(HWND h,const Json& version);
    std::pair<int,int> widths(HWND h,int width) const;
    void draw(HWND h,const DRAWITEMSTRUCT& d,bool hot,bool hit,bool disabled) const;
} conflictNotice;
