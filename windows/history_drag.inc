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
    void cancel(HWND h) {
        if(mode==Idle)return;
        auto item=GetDlgItem(h,ITEMS);
        bool mouse=mode!=Keyboard;
        bool show=active() && opened==generation;
        mode=Idle;slot=target=pressed=-1;source.clear();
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
