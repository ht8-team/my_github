// Keep a snapshot while the history list may fetch older pages. Only read
// author and subject for additional commits when the user opens this tab.
struct RangeDetails {
    struct Entry {
        std::wstring sha,title,author;
        bool extra;
        Entry(const Json& row,bool additional):sha(wide(row.value("sha",""))),
            title(wide(row.value("title",""))),author(wide(row.value("author",""))),extra(additional){}
    };
    std::vector<Entry> included,excluded;
    std::vector<size_t> visible;
    Json extraIds;
    size_t loaded=0;
    bool outside,initialized=false;
    std::string folder=desktop.path;
    std::wstring endpoints,error;
    std::future<LocalResult> task;
    explicit RangeDetails(bool out):outside(out) {
        const auto& summary=localView.summary;
        const auto& info=summary.rangeInfo;
        auto base=info.value("base","");
        endpoints=(base.empty()?std::wstring(L"空树"):wide(base.substr(0,8)))+L"  →  "+wide(summary.sha.substr(0,8));
        extraIds=info.at("extraIds");
        for(int i:localView.commits.rows) {
            const auto& row=rows.at(i);
            (summary.excluded.contains(row.value("sha",""))?excluded:included).emplace_back(row,false);
        }
    }
    const auto& entries() const {return outside?excluded:included;}
    size_t remaining() const {return outside?0:extraIds.size()-loaded;}
    const Entry* current(HWND h) const {
        auto i=size_t(send(h,ITEMS,LB_GETCURSEL));
        return i<visible.size()?&entries()[visible[i]]:nullptr;
    }
    void update(HWND h) const {
        enabled(h,RANGE_COPY,current(h)!=nullptr);
        ShowWindow(GetDlgItem(h,RANGE_MORE),remaining()?SW_SHOWNA:SW_HIDE);
        enabled(h,RANGE_MORE,!task.valid());
        set(h,RANGE_MORE,task.valid()?L"正在读取…":error.empty()?L"加载更多":L"重试");
        set(h,INFO,outside?L"以下选中提交不在比较范围内。":
            !error.empty()?error:L"范围内的修改可能互相抵消。文件列表显示两端的净变化。");
        auto count=displayCount(visible.size())+L" / "+displayCount(entries().size()+remaining());
        if(remaining())count+=L"    待读取 "+displayCount(remaining());
        set(h,RANGE_COUNT,count);
    }
    void filter(HWND h,bool keep=false) {
        const auto query=trimCommitField(text(h,QUERY));
        auto old=keep?int(send(h,ITEMS,LB_GETCURSEL)):0;
        auto top=keep?int(send(h,ITEMS,LB_GETTOPINDEX)):0;
        send(h,ITEMS,WM_SETREDRAW,FALSE);
        send(h,ITEMS,LB_RESETCONTENT);
        visible.clear();
        for(size_t i=0;i<entries().size();++i) {
            const auto& e=entries()[i];
            auto name=e.title+L"    "+e.author+L"    "+e.sha;
            if(!query.empty() && FindStringOrdinal(FIND_FROMSTART,name.c_str(),int(name.size()),
               query.c_str(),int(query.size()),TRUE)<0)continue;
            if(e.extra)name+=L"    额外计入";
            if(send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)name.c_str())<0)break;
            visible.push_back(i);
        }
        if(!visible.empty()) {
            send(h,ITEMS,LB_SETCURSEL,size_t(old)<visible.size()?old:0);
            send(h,ITEMS,LB_SETTOPINDEX,std::max(0,top));
        }
        send(h,ITEMS,WM_SETREDRAW,TRUE);
        set(h,OPT_EMPTY,!query.empty()?L"已加载的提交中没有匹配项。":outside?L"所有选中提交都在范围内。":L"没有可显示的提交。");
        ShowWindow(GetDlgItem(h,ITEMS),visible.empty()?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),visible.empty()?SW_SHOWNA:SW_HIDE);
        update(h);
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE|RDW_ERASE);
    }
    void load(HWND h) {
        if(!remaining() || task.valid())return;
        auto ids=Json::array();
        for(size_t i=loaded;i<extraIds.size() && ids.size()<100;++i)ids.push_back(extraIds.at(i));
        error.clear();
        task=readLocalAsync(folder,{{"op","rangeCommits"},{"ids",std::move(ids)}});
        SetTimer(h,1,35,nullptr);update(h);
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        KillTimer(h,1);
        auto result=task.get();
        if(!result.data.value("ok",false) || !result.data.contains("rows"))
            error=wide(result.data.value("error","仓库不可用，请刷新历史记录。"));
        else for(const auto& row:result.data.at("rows")) {
            included.emplace_back(row,true);++loaded;
        }
        if(!outside)filter(h,true);
    }
    void selectTab(HWND h,bool out) {
        outside=out;
        CheckDlgButton(h,RANGE_IN,out?BST_UNCHECKED:BST_CHECKED);
        CheckDlgButton(h,RANGE_OUT,out?BST_CHECKED:BST_UNCHECKED);
        filter(h);
        if(!loaded && error.empty())load(h);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        auto u=[&](int n){return px(h,n);};
        auto dc=d.hDC;auto r=d.rcItem;
        bool picked=(d.itemState&ODS_SELECTED)!=0;
        fill(dc,r,picked?highlight:surface);
        if(d.itemID>=visible.size())return;
        const auto& e=entries()[visible[d.itemID]];
        int mid=(r.top+r.bottom)/2,right=r.right-u(12),left=r.left+u(12);
        if(picked)fill(dc,{r.left,r.top,r.left+u(3),r.bottom},blue);
        if(e.extra) {
            auto edge=right-labelWidth(dc,L"额外计入",smallFont);
            label(dc,{edge,r.top+u(3),right,mid},L"额外计入",smallFont,accent);
            right=edge-u(12);
        }
        label(dc,{left,r.top+u(3),right,mid},subjectLabel(e.title),compactBold,ink);
        label(dc,{left,mid,r.right-u(12),r.bottom-u(3)},e.sha.substr(0,8)+L"    "+e.author,compactFont,muted);
        if(!picked)fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
        if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    }
    static LRESULT CALLBACK keys(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
        auto h=GetParent(item);
        int id=GetDlgCtrlID(item);
        if(msg==WM_GETDLGCODE || msg==WM_KEYDOWN) {
            bool copy=id==ITEMS && w=='C' && GetKeyState(VK_CONTROL)<0;
            bool tab=id!=ITEMS && (w==VK_LEFT || w==VK_RIGHT || w==VK_RETURN);
            if(copy || tab) {
                if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
                if(copy)SendMessageW(h,WM_COMMAND,RANGE_COPY,0);
                else {
                    int target=w==VK_RETURN?id:id==RANGE_IN?RANGE_OUT:RANGE_IN;
                    SetFocus(GetDlgItem(h,target));send(h,target,BM_CLICK);
                }
                return 0;
            }
        }
        return DefSubclassProc(item,msg,w,l);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<RangeDetails*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_MEASUREITEM && w==ITEMS) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,46);return TRUE;
        }
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<RangeDetails*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
            for(int id:{ITEMS,RANGE_IN,RANGE_OUT})SetWindowSubclass(GetDlgItem(h,id),keys,3,0);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            for(int id:{INFO,RANGE_COUNT,OPT_EMPTY})send(h,id,WM_SETFONT,(WPARAM)compactFont,TRUE);
            set(h,HEADING,L"比较范围    "+self->endpoints);
            set(h,RANGE_IN,L"计入  "+displayCount(self->included.size()+self->extraIds.size()));
            set(h,RANGE_OUT,L"未计入  "+displayCount(self->excluded.size()));
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"筛选已加载的提交摘要、作者或 ID");
            send(h,QUERY,EM_SETLIMITTEXT,256);
            fitDialogRows(h,ITEMS,std::max({size_t(3),self->included.size()+self->extraIds.size(),self->excluded.size()}));
            RECT r{};GetWindowRect(GetDlgItem(h,ITEMS),&r);MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
            MoveWindow(GetDlgItem(h,OPT_EMPTY),r.left,r.top,r.right-r.left,r.bottom-r.top,FALSE);
            // Moving the dialog can focus the first radio button and send
            // BN_CLICKED before WM_INITDIALOG has finished. The command that
            // opened the dialog owns the initial tab.
            SetFocus(GetDlgItem(h,QUERY));
            self->selectTab(h,self->outside);
            self->initialized=true;return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_DRAWITEM && w==ITEMS){self->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
        if(msg==WM_TIMER && w==1){self->poll(h);return TRUE;}
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg!=WM_COMMAND)return FALSE;
        switch(LOWORD(w)) {
            case IDOK:case IDCANCEL:EndDialog(h,IDCANCEL);return TRUE;
            case RANGE_IN:case RANGE_OUT:
                if(self->initialized && HIWORD(w)==BN_CLICKED && self->outside!=(LOWORD(w)==RANGE_OUT))
                    self->selectTab(h,LOWORD(w)==RANGE_OUT);
                return TRUE;
            case QUERY:if(HIWORD(w)==EN_CHANGE)self->filter(h);return TRUE;
            case ITEMS:if(HIWORD(w)==LBN_SELCHANGE)self->update(h);return TRUE;
            case RANGE_MORE:self->load(h);return TRUE;
            case RANGE_COPY:
                if(auto e=self->current(h))set(h,INFO,Reader::copyUnicode(h,e->sha)?L"已复制完整提交 ID":L"无法写入剪贴板，请重试。");
                return TRUE;
        }
        return FALSE;
    }
};
void showRangeDetails(HWND h,bool outside) {
    if(!localMode || !localLog || desktop.task.valid() || !localView.commits.multiple() ||
       !localView.summary.rangeInfo.is_object())return;
    listTips.clear();
    RangeDetails view(outside);
    DialogBoxParamW(app,MAKEINTRESOURCEW(RANGE_DIALOG),h,RangeDetails::proc,(LPARAM)&view);
    if(view.task.valid()) {
        desktop.operation="discardPreview";desktop.task=std::move(view.task);desktop.controls(h);
    }
}
