// Native icon buttons expose the same description on hover and F1.
// Resolve the text on demand, after keyboard and visibility checks.
bool workspaceButtonInput(HWND h,HWND item,int id,UINT msg,WPARAM w,LPARAM l) {
    bool showing=listTips.visible && listTips.list==item;
    if(showing && (msg==WM_MOUSELEAVE || msg==WM_KILLFOCUS || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN ||
       msg==WM_SIZE || msg==WM_ENABLE || msg==WM_SHOWWINDOW || msg==WM_DESTROY || msg==WM_SETTEXT))
        listTips.clear();
    bool filter=filterButton(id);
    if(!localMode || (filter?(localLog || localView.stash):!localLog) || !IsWindowVisible(item) || !IsWindowEnabled(item))return false;
    if(msg==WM_MOUSEMOVE && hovered!=item) {
        TRACKMOUSEEVENT track{sizeof track,TME_HOVER|TME_LEAVE,item,450};
        TrackMouseEvent(&track);
    }
    bool key=msg==WM_GETDLGCODE || msg==WM_KEYDOWN;
    if(msg==WM_CHAR && (w==VK_RETURN || (id==LOG_COPY && w==3)))return true;
    if(msg!=WM_MOUSEHOVER) {
        if(!key || GetKeyState(VK_MENU)<0 || GetKeyState(VK_SHIFT)<0)return false;
        bool copy=id==LOG_COPY && w=='C' && GetKeyState(VK_CONTROL)<0;
        if(!copy && (GetKeyState(VK_CONTROL)<0 ||
           (w!=VK_F1 && w!=VK_RETURN && !(showing && w==VK_ESCAPE))))return false;
        if(msg==WM_GETDLGCODE)return true;
        listTips.clear();
        if(w==VK_ESCAPE || (l&(1L<<30)))return true;
        if(w==VK_RETURN || copy){send(h,id,BM_CLICK);return true;}
    }
    auto note=filter?filterButtonHint(h,id):historyMetaHint(h,id);
    if(note.empty())return false;
    if(note.size()>2048) {
        note.resize(IS_HIGH_SURROGATE(note[2047])?2047:2048);
        note+=L"…";
    }
    RECT box{};GetClientRect(item,&box);
    listTips.clear();listTips.list=item;
    listTips.show(item,-1,{px(h,4),box.bottom},std::move(note));
    return true;
}
