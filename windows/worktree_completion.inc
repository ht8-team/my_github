// Included in WorktreeForm. Only the dialog's immutable source snapshot is
// searched. Selecting a row fills the edit and never invokes the default button.
struct BranchHints {
    struct Entry {
        std::wstring name,folded,tip;
        bool remote;
    };
    std::vector<Entry> entries;
    std::vector<size_t> rows;
    ChangeList search;
    ListTips tip;
    bool open=false,composing=false,inserting=false,remoteChoice=false;
    int pressed=-1;
    WPARAM swallow=0;
    std::wstring caption;
    void load(const Json& local,const Json& tracking) {
        if(!entries.empty())return;
        entries.reserve(local.size()+tracking.size());
        for(auto tips:{&local,&tracking})for(const auto& [ref,id]:tips->items()) {
            auto name=wide(ref);
            entries.push_back({name,ChangeList::fold(name),wide(id.get_ref<const std::string&>().substr(0,8)),tips==&tracking});
        }
    }
    void describe(HWND h,int row) {
        if(!open || size_t(row)>=rows.size())return;
        RECT r{};
        auto list=GetDlgItem(h,HINT_LIST);
        if(send(h,HINT_LIST,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR)return;
        const auto& entry=entries[rows[row]];
        if(!tip.window)tip.init(h);
        tip.clear();tip.list=list;tip.index=row;
        tip.show(list,row,{px(h,12),r.bottom-px(h,10)},entry.name+
            (entry.remote?L"\r\n远程跟踪分支    ":L"\r\n本地分支    ")+entry.tip);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        auto u=[&](int n){return px(h,n);};
        auto dc=d.hDC;auto r=d.rcItem;
        bool title=d.CtlID==HINT_TITLE;
        bool on=!title && (d.itemState&ODS_SELECTED);
        fill(dc,r,title?canvas:on?blue:surface);
        fill(dc,{r.left,r.top,r.left+1,r.bottom},border());
        fill(dc,{r.right-1,r.top,r.right,r.bottom},border());
        RECT bounds{};GetClientRect(d.hwndItem,&bounds);
        if(title)fill(dc,{r.left,r.top,r.right,r.top+1},border());
        if(title || r.bottom==bounds.bottom)fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
        r.left+=u(10);r.right-=u(10);
        if(title) {
            label(dc,r,caption,compactBold,ink);
            r.left+=labelWidth(dc,caption,compactBold)+u(12);
            if(r.right>r.left)label(dc,r,L"↑↓ 选择    Tab 填入    F1 详情    Esc 收起",smallFont,muted,DT_RIGHT);
            return;
        }
        if(d.itemID>=rows.size())return;
        const auto& item=entries[rows[d.itemID]];
        auto fg=on?white:ink,minor=on?white:muted;
        int middle=(r.top+r.bottom)/2;
        glyph(dc,BRANCH_PICK,r.left,middle-u(8),u(16),minor);r.left+=u(23);
        auto details=(item.remote?L"远程    ":L"本地    ")+item.tip;
        label(dc,r,details,smallFont,minor,DT_RIGHT);
        r.right-=labelWidth(dc,details,smallFont)+u(12);
        ChangeList::Spans spans;
        if(!search.query.empty() && labelWidth(dc,item.name,compactBold)<=r.right-r.left &&
           search.rank(item.folded,&spans)) {
            int pos=0;
            auto part=[&](int end,HFONT font,COLORREF color) {
                if(end<=pos)return;
                auto value=item.name.substr(pos,end-pos);
                label(dc,r,value,font,color);
                r.left+=labelWidth(dc,value,font);pos=end;
            };
            for(auto [start,end]:spans){part(start,compactFont,fg);part(end,compactBold,on?white:accent);}
            part(int(item.name.size()),compactFont,fg);
        } else label(dc,r,item.name,compactFont,fg);
    }
} hints;

void hideHints(HWND h) {
    if(!hints.open)return;
    hints.open=false;hints.pressed=-1;hints.tip.clear();
    if(GetCapture()==GetDlgItem(h,HINT_LIST))ReleaseCapture();
    for(int id:{HINT_LIST,HINT_TITLE})ShowWindow(GetDlgItem(h,id),SW_HIDE);
    send(h,HINT_LIST,LB_RESETCONTENT);
    hints.rows.clear();
    for(int id:{INFO,REPO_DIVIDER,REPO_LOCATION})ShowWindow(GetDlgItem(h,id),SW_SHOWNA);
    enabled(h,IDOK,!writing && !pending && !task.valid() && request.contains("plan") && matchesSource());
}
void showHints(HWND h,bool all=false) {
    if(reviewing() || writing || !version.is_object() || hints.composing || hints.inserting ||
       GetFocus()!=GetDlgItem(h,NEW_BRANCH) || !matchesSource()){hideHints(h);return;}
    hints.load(branchTips,trackingTips);
    auto value=text(h,NEW_BRANCH);
    hints.search.query=all?L"":ChangeList::fold(value);
    std::vector<std::pair<int,size_t>> hits;
    for(size_t i=0;i<hints.entries.size();++i) {
        auto& entry=hints.entries[i];
        int score=entry.name==value?80000:entry.folded==hints.search.query?70000:hints.search.rank(entry.folded);
        if(score)hits.emplace_back(score,i);
    }
    if(hits.empty()){hideHints(h);return;}
    if(!hints.search.query.empty())
        std::stable_sort(hits.begin(),hits.end(),[](auto a,auto b){return a.first>b.first;});
    auto list=GetDlgItem(h,HINT_LIST);
    if(!hints.open) {
        for(int id:{INFO,REPO_DIVIDER,REPO_LOCATION})ShowWindow(GetDlgItem(h,id),SW_HIDE);
        hints.open=true;enabled(h,IDOK,false);
    }
    hints.pressed=-1;hints.tip.clear();
    ShowWindow(list,SW_HIDE);
    send(h,HINT_LIST,LB_RESETCONTENT);
    hints.rows.clear();
    int choice=0;
    send(h,HINT_LIST,LB_INITSTORAGE,hits.size(),hits.size()*80);
    for(auto [score,index]:hits) {
        const auto& item=hints.entries[index];
        auto full=item.name+(item.remote?L"    远程    ":L"    本地    ")+item.tip;
        auto row=send(h,HINT_LIST,LB_ADDSTRING,0,(LPARAM)full.c_str());
        if(row<0){hideHints(h);return;}
        if(score==80000 && item.remote==hints.remoteChoice)choice=int(row);
        hints.rows.push_back(index);
    }
    hints.caption=(hints.search.query.empty()?L"已有分支    ":L"匹配分支    ")+std::to_wstring(hits.size());
    set(h,HINT_TITLE,hints.caption);
    // Measure against the resource controls, independent of main-window zoom.
    RECT title{},button{};GetWindowRect(GetDlgItem(h,HINT_TITLE),&title);GetWindowRect(GetDlgItem(h,IDOK),&button);
    MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&title),2);
    MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&button),2);
    int room=button.top-title.bottom-px(h,6);
    int page=std::clamp(room/px(h,25),1,4);
    int height=std::clamp(room/page,px(h,20),px(h,31));
    send(h,HINT_LIST,LB_SETITEMHEIGHT,0,height);
    SetWindowPos(list,HWND_TOP,title.left,title.bottom,title.right-title.left,
        height*std::min<int>(page,int(hits.size())),SWP_NOACTIVATE|SWP_SHOWWINDOW);
    send(h,HINT_LIST,LB_SETCURSEL,choice);
    ShowWindow(GetDlgItem(h,HINT_TITLE),SW_SHOWNA);
    InvalidateRect(GetDlgItem(h,HINT_TITLE),nullptr,FALSE);
}
void insertHint(HWND h,int row) {
    if(!hints.open || size_t(row)>=hints.rows.size() || hints.composing ||
       GetFocus()!=GetDlgItem(h,NEW_BRANCH) || !matchesSource()){hideHints(h);return;}
    auto& item=hints.entries[hints.rows[row]];
    hideHints(h);
    hints.inserting=true;hints.remoteChoice=item.remote;
    send(h,NEW_BRANCH,EM_SETSEL,0,-1);
    send(h,NEW_BRANCH,EM_REPLACESEL,TRUE,(LPARAM)item.name.c_str());
    send(h,NEW_BRANCH,EM_SCROLLCARET);
    if(text(h,REPO_NAME).empty())suggest(h,item.name);
    hints.inserting=false;
    changed(h);
}
static LRESULT CALLBACK hintInput(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
    auto& form=*reinterpret_cast<WorktreeForm*>(data);
    auto& state=form.hints;
    auto h=GetParent(item);
    if(GetDlgCtrlID(item)==HINT_LIST) {
        if(msg==WM_CAPTURECHANGED)state.pressed=-1;
        if(msg==WM_MOUSELEAVE || msg==WM_MOUSEWHEEL || msg==WM_VSCROLL || msg==WM_LBUTTONDOWN)
            state.tip.clear();
        if(msg==WM_MOUSEHOVER) {
            auto hit=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
            if(!HIWORD(hit) && !(w&MK_LBUTTON))state.describe(h,LOWORD(hit));
            return 0;
        }
        if(msg==WM_MOUSEMOVE) {
            TRACKMOUSEEVENT track{sizeof track,TME_HOVER|TME_LEAVE,item,500};
            TrackMouseEvent(&track);
        }
        if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP || msg==WM_LBUTTONDBLCLK || msg==WM_MOUSEMOVE) {
            auto hit=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
            int row=HIWORD(hit)?-1:LOWORD(hit);
            if(row!=state.tip.index)state.tip.clear();
            if(row>=0 && SendMessageW(item,LB_GETCURSEL,0,0)!=row)SendMessageW(item,LB_SETCURSEL,row,0);
            if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK){state.pressed=row;SetCapture(item);}
            if(msg==WM_LBUTTONUP) {
                bool pick=row>=0 && state.pressed==row;
                if(GetCapture()==item)ReleaseCapture();
                if(pick)form.insertHint(h,row);
            }
            return 0;
        }
        return DefSubclassProc(item,msg,w,l);
    }
    if(msg==WM_KILLFOCUS){state.composing=false;state.swallow=0;form.hideHints(h);}
    if(msg==WM_IME_STARTCOMPOSITION){state.composing=true;form.hideHints(h);}
    if(msg==WM_IME_ENDCOMPOSITION) {
        auto result=DefSubclassProc(item,msg,w,l);
        state.composing=false;form.showHints(h);return result;
    }
    // A held Enter after acceptance must not submit the completed preview.
    if(state.swallow && w==state.swallow) {
        if(msg==WM_CHAR)return 0;
        // WM_GETDLGCODE carries an MSG pointer, not the key's repeat bit.
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN && (l&(1L<<30)))return 0;
    }
    if(msg==WM_KEYUP || msg==WM_KEYDOWN)state.swallow=0;
    if(!state.composing && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && GetKeyState(VK_CONTROL)>=0 &&
       GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0) {
        bool arrows=w==VK_UP || w==VK_DOWN;
        if(arrows || (state.open && (w==VK_RETURN || w==VK_TAB || w==VK_ESCAPE || w==VK_F1 || w==VK_PRIOR || w==VK_NEXT))) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(!state.open){form.showHints(h,true);return 0;}
            int row=int(send(h,HINT_LIST,LB_GETCURSEL)),count=int(state.rows.size());
            if(w==VK_F1){state.describe(h,row);return 0;}
            state.tip.clear();
            if(w==VK_ESCAPE || w==VK_TAB || w==VK_RETURN) {
                state.swallow=w;
                if(w==VK_ESCAPE)form.hideHints(h);
                else if(!(l&(1L<<30)))form.insertHint(h,row);
            } else if(arrows)send(h,HINT_LIST,LB_SETCURSEL,(row+(w==VK_DOWN?1:count-1))%count);
            else {
                RECT r{};GetClientRect(GetDlgItem(h,HINT_LIST),&r);
                int page=int(r.bottom/send(h,HINT_LIST,LB_GETITEMHEIGHT));
                send(h,HINT_LIST,LB_SETCURSEL,std::clamp(row+(w==VK_NEXT?page:-page),0,count-1));
            }
            return 0;
        }
    }
    return DefSubclassProc(item,msg,w,l);
}
