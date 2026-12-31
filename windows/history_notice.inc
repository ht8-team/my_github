// A banner is transient. Keep the last pick receipt for the branch menu
// until its checkout, account or either participating branch changes.
struct HistoryNotice {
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
    void sync(HWND h);
    void dismiss(HWND h);
    void tick(HWND h,ULONGLONG now);
    void invoke(HWND h,int id);
    void draw(HWND h,const DRAWITEMSTRUCT& d,bool hot,bool hit,bool disabled) const;
} historyNotice;
