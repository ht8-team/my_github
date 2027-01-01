// A list row is a branch-relative position. Reflog indexes are shared by all
// branches, and two saves can have the same commit ID.
struct StashScope {
    unsigned opened=generation,revision=desktop.revision;
    std::string owner=recentOwner(),root=desktop.path;
    Json version=desktop.version,checkout=desktop.checkout,records=localView.stashes;
    bool viewing=localView.stash;
    size_t position=desktop.stashPosition;
    int file=desktop.fileIndex;

    bool current() const {
        return localMode && !localLog && !localView.merging() && !localView.detached &&
            !desktop.task.valid() && desktop.pendingPath.empty() && generation==opened && revision==desktop.revision &&
            owner==recentOwner() && root==desktop.path && checkout==desktop.checkout && version==desktop.version &&
            records==localView.stashes && viewing==localView.stash &&
            (!viewing || (position==desktop.stashPosition && file==desktop.fileIndex));
    }
};

struct StashCatalog {
    struct Entry {
        std::wstring sha;
        long long stamp;
        FileJump files;
        explicit Entry(const Json& row):sha(wide(row.value("sha",""))),stamp(row.value("time",-1LL)),
            files(row.at("files"),0){}
    };
    struct Page {
        std::vector<Entry> entries;
        std::wstring error;
        bool more=false;
    };
    struct Hit {size_t position;int file,score;};
    StashScope scope;
    std::future<Page> task;
    std::vector<Entry> entries;
    std::vector<Hit> hits;
    std::optional<Hit> choice;
    bool more=true,closing=false;
    std::wstring error;

    std::optional<Hit> selected(HWND h) const {
        auto i=size_t(send(h,ITEMS,LB_GETCURSEL));
        if(i>=hits.size())return {};
        return hits[i];
    }
    void update(HWND h) const {
        bool loading=task.valid(),ready=!loading && error.empty() && !hits.empty();
        set(h,RANGE_COUNT,L"匹配 "+displayCount(hits.size())+L"    已加载 "+displayCount(entries.size())+
            L" / "+displayCount(scope.records.size()));
        enabled(h,RANGE_COPY,ready);
        enabled(h,IDOK,ready);
        enabled(h,RANGE_MORE,more && !loading && error.empty());
        ShowWindow(GetDlgItem(h,RANGE_MORE),more && error.empty()?SW_SHOWNA:SW_HIDE);
        set(h,INFO,!error.empty()?error:loading?L"正在读取本地搁置记录…":
            more?L"仅搜索已加载的记录。加载更多可查找更早的更改。":L"↑ ↓ 选择    Enter 查看差异    Ctrl+C 复制搁置 ID");
        set(h,OPT_EMPTY,!error.empty()?L"无法继续读取，请关闭后刷新仓库。":loading?L"正在读取文件列表…":
            more?L"已加载的记录中没有匹配项。":L"没有匹配的搁置记录。");
        ShowWindow(GetDlgItem(h,ITEMS),hits.empty()?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),hits.empty()?SW_SHOWNA:SW_HIDE);
    }
    // Keep a single result per stash. Opening a match should show the exact
    // file layer that matched, including the source of a rename.
    void match(const std::wstring& query) {
        hits.clear();
        for(size_t i=0;i<entries.size();++i) {
            auto& entry=entries[i];
            auto& files=entry.files;
            if(files.entries.empty())continue;
            files.search.query=files.previous.query=query;
            int current=scope.viewing && i==scope.position && size_t(scope.file)<files.entries.size()?scope.file:0;
            if(query.empty() || entry.sha.starts_with(query)) {
                hits.push_back({i,current,query.empty()?1:130000});continue;
            }
            Hit best{i,0,0};
            for(int j=0;j<int(files.entries.size());++j) {
                int score=2*files.search.rank(files.search.paths[j]);
                if(!files.previous.paths[j].empty())
                    score=std::max(score,2*files.previous.rank(files.previous.paths[j])-1);
                if(score>best.score || (score==best.score && j==current))best={i,j,score};
            }
            if(best.score)hits.push_back(best);
        }
        if(!query.empty())std::stable_sort(hits.begin(),hits.end(),[](Hit a,Hit b){return a.score>b.score;});
    }
    void filter(HWND h,bool append=false) {
        auto query=ChangeList::fold(trimCommitField(text(h,QUERY)));
        auto before=selected(h);
        int top=int(send(h,ITEMS,LB_GETTOPINDEX));
        send(h,ITEMS,WM_SETREDRAW,FALSE);send(h,ITEMS,LB_RESETCONTENT);
        match(query);
        int focus=0;
        auto preferred=append && before?before->position:
            query.empty() && scope.viewing?scope.position:entries.size();
        for(int i=0;i<int(hits.size());++i) {
            auto hit=hits[i];
            if(hit.position==preferred)focus=i;
            const auto& entry=entries[hit.position];
            const auto& file=entry.files.entries[hit.file];
            auto name=displayCount(hit.position+1)+L"    "+file.path+L"    "+file.group+L"    "+
                displayCount(entry.files.entries.size())+L" 项更改    "+formatTimestamp(entry.stamp,true)+L"    "+entry.sha;
            if(!file.oldPath.empty())name+=L"    "+file.oldPath;
            if(send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)name.c_str())!=i) {
                hits.clear();send(h,ITEMS,LB_RESETCONTENT);error=L"无法显示全部记录，请关闭后重试。";break;
            }
        }
        if(!hits.empty()) {
            if(append && before)send(h,ITEMS,LB_SETTOPINDEX,std::max(0,top));
            send(h,ITEMS,LB_SETCURSEL,focus);
        }
        send(h,ITEMS,WM_SETREDRAW,TRUE);
        update(h);
        RedrawWindow(h,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
    void load(HWND h) {
        if(task.valid() || !more || !error.empty())return;
        Json q={{"op","stashCatalog"},{"version",scope.version},{"stashes",scope.records},{"offset",entries.size()}};
        if(scope.checkout.is_object())q["branchCheckout"]=scope.checkout;
        try {
            if(!SetTimer(h,1,35,nullptr))throw std::runtime_error("timer");
            task=std::async(std::launch::async,[root=scope.root,q=std::move(q)] {
                Page page;
                auto result=mygh::local(root,q);
                if(!result.value("ok",false))page.error=wide(result.value("error","读取搁置记录失败。"));
                else {
                    page.more=!result.at("next").is_null();
                    for(const auto& row:result.at("entries"))page.entries.emplace_back(row);
                }
                return page;
            });
        } catch(...) {KillTimer(h,1);error=L"无法启动读取，请关闭后重试。";}
        update(h);
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        KillTimer(h,1);
        Page page;
        try {page=task.get();}
        catch(...) {page.error=L"读取搁置记录失败，请关闭后重试。";}
        if(closing || !scope.current()){EndDialog(h,IDCANCEL);return;}
        error=std::move(page.error);more=page.more;
        if(!error.empty()){update(h);return;}
        for(auto& entry:page.entries)entries.push_back(std::move(entry));
        // Reopening from a later page must highlight the record being viewed.
        if(more && scope.viewing && scope.position>=entries.size() && text(h,QUERY).empty()) {
            load(h);return;
        }
        filter(h,true);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        auto dc=d.hDC;auto r=d.rcItem;
        auto u=[&](int n){return px(h,n);};
        bool picked=d.itemState&ODS_SELECTED,focus=picked && GetFocus()==d.hwndItem;
        fill(dc,r,focus?blue:picked?highlight:surface);
        if(d.itemID>=hits.size())return;
        auto hit=hits[d.itemID];
        const auto& entry=entries[hit.position];
        const auto& files=entry.files;
        const auto& file=files.entries[hit.file];
        const auto& fonts=uiFonts(h);
        int mid=(r.top+r.bottom)/2,right=r.right-u(12),left=u(37);
        bool current=scope.viewing && hit.position==scope.position;
        if(picked)fill(dc,{0,r.top,u(3),r.bottom},blue);
        else fill(dc,{0,r.bottom-1,r.right,r.bottom},border());
        auto fg=focus?white:ink,secondary=focus?white:muted;
        fileStatus(h,dc,u(11),mid,file.kind,focus);
        auto count=displayCount(files.entries.size())+L" 项更改";
        if(current)count=L"正在查看    "+count;
        int edge=right-labelWidth(dc,count,fonts.smallFont);
        label(dc,{edge,r.top+u(4),right,mid},count,fonts.smallFont,current && !focus?accent:secondary);
        previewPaths(h,dc,{left,r.top+u(4),edge-u(12),mid},file.oldPath,file.path,fg,secondary,
            fonts.compactBold,hit.file,focus,files.search,files.previous);
        auto detail=L"#"+displayCount(hit.position+1)+L"    "+entry.sha.substr(0,8)+L"    ·    "+file.group+L"    ·    "+wide(file.kind);
        auto date=formatTimestamp(entry.stamp,true);
        edge=right-labelWidth(dc,date,fonts.smallFont);
        label(dc,{left,mid,edge-u(10),r.bottom-u(4)},detail,fonts.smallFont,secondary);
        label(dc,{edge,mid,right,r.bottom-u(4)},date,fonts.smallFont,secondary);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_MEASUREITEM && w==ITEMS) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,54);return TRUE;
        }
        auto self=reinterpret_cast<StashCatalog*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<StashCatalog*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            for(int id:{QUERY,ITEMS})SetWindowSubclass(GetDlgItem(h,id),FileJump::keys,1,'J');
            const auto& fonts=uiFonts(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)fonts.heading,TRUE);
            for(int id:{INFO,RANGE_COUNT,OPT_EMPTY})send(h,id,WM_SETFONT,(WPARAM)fonts.compactFont,TRUE);
            set(h,HEADING,L"搁置记录    ·    "+wide(self->scope.version.value("branch","")));
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"输入文件名、新旧路径或搁置 ID 前缀");
            send(h,QUERY,EM_SETLIMITTEXT,1024);
            fitDialogRows(h,ITEMS,std::max<size_t>(3,self->scope.records.size()));
            RECT r{};GetWindowRect(GetDlgItem(h,ITEMS),&r);MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
            MoveWindow(GetDlgItem(h,OPT_EMPTY),r.left,r.top,r.right-r.left,r.bottom-r.top,FALSE);
            self->load(h);SetFocus(GetDlgItem(h,QUERY));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_TIMER && w==1){self->poll(h);return TRUE;}
        if(msg==WM_DRAWITEM) {
            if(w!=ITEMS)return repositoryDivider(w,l);
            self->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
            if(self->task.valid()) {
                self->closing=true;
                enabled(h,QUERY,false);enabled(h,IDCANCEL,false);
                set(h,INFO,L"正在结束本页读取，完成后将自动关闭…");
            }
            else EndDialog(h,IDCANCEL);
            return TRUE;
        }
        if(msg!=WM_COMMAND)return FALSE;
        if(LOWORD(w)==QUERY && HIWORD(w)==EN_CHANGE){self->filter(h);return TRUE;}
        if(self->task.valid() || !self->error.empty())return LOWORD(w)==IDOK;
        if(LOWORD(w)==RANGE_MORE){SetFocus(GetDlgItem(h,QUERY));self->load(h);return TRUE;}
        auto hit=self->selected(h);
        if(!hit)return LOWORD(w)==IDOK;
        if(LOWORD(w)==RANGE_COPY) {
            set(h,INFO,Reader::copyUnicode(h,self->entries[hit->position].sha)?L"已复制完整搁置 ID":L"无法写入剪贴板，请重试。");
            return TRUE;
        }
        if(LOWORD(w)==IDOK){self->choice=hit;EndDialog(h,IDOK);return TRUE;}
        return FALSE;
    }
};

void chooseStash(HWND h) {
    if(localLog){set(h,STATUS,L"请先按 Ctrl+1 切换到变更页。");return;}
    if(localView.stashes.empty()){set(h,STATUS,L"当前分支没有 MyGitHub 搁置记录。");return;}
    StashCatalog picker;
    if(!picker.scope.current() ||
       DialogBoxParamW(app,MAKEINTRESOURCEW(STASH_CATALOG_DIALOG),h,StashCatalog::proc,(LPARAM)&picker)!=IDOK ||
       !picker.choice || !picker.scope.current())return;
    auto hit=*picker.choice;
    if(picker.scope.viewing && hit.position==picker.scope.position && hit.file==picker.scope.file)return;
    desktop.showStash(h,hit.position,hit.file);
}

// Discard always applies to the complete record. Show all layers even when
// the user arrived here through a search for a single file.
struct StashDrop {
    StashScope scope;
    FileJump files{localView.files,desktop.fileIndex};
    std::wstring detail;
    void copy(HWND h) const {
        auto row=size_t(send(h,STASH_DROP_FILES,LB_GETCURSEL));
        if(row>=files.entries.size())return;
        set(h,DISCARD_SCOPE,Reader::copyUnicode(h,files.entries[row].path)?
            L"已复制完整相对路径":L"暂时无法复制路径，请重试。");
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_MEASUREITEM && w==STASH_DROP_FILES) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,32);return TRUE;
        }
        auto self=reinterpret_cast<StashDrop*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<StashDrop*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            auto& files=self->files;
            auto& scope=self->scope;
            fitDialogRows(h,STASH_DROP_FILES,files.entries.size());styleDialog(h);
            const auto& fonts=uiFonts(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)fonts.heading,TRUE);
            for(int id:{DISCARD_SCOPE,INFO})send(h,id,WM_SETFONT,(WPARAM)fonts.compactFont,TRUE);
            auto sha=wide(scope.records.at(scope.position).value("sha","").substr(0,8));
            set(h,HEADING,L"丢弃第 "+displayCount(scope.position+1)+L" 条搁置记录  "+sha+
                L"  中的全部 "+displayCount(files.entries.size())+L" 项更改？");
            self->detail=formatTimestamp(desktop.stashTime,true)+L"    ·    "+wide(scope.version.value("branch",""));
            set(h,DISCARD_SCOPE,self->detail);
            for(const auto& file:files.entries) {
                auto name=file.group+L"    "+file.path+L"    "+wide(file.kind);
                if(!file.oldPath.empty())name+=L"    "+file.oldPath;
                int index=int(files.search.indices.size());
                files.search.indices.push_back(index);
                if(send(h,STASH_DROP_FILES,LB_ADDSTRING,0,(LPARAM)name.c_str())!=index) {
                    EndDialog(h,IDCANCEL);return TRUE;
                }
            }
            send(h,STASH_DROP_FILES,LB_SETCURSEL,scope.file);
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=STASH_DROP_FILES)return repositoryDivider(w,l);
            self->files.draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg==WM_VKEYTOITEM) {
            bool copy=LOWORD(w)=='C' && GetKeyState(VK_CONTROL)<0;
            if(copy)self->copy(h);
            SetWindowLongPtrW(h,DWLP_MSGRESULT,copy?-2:-1);return TRUE;
        }
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg!=WM_COMMAND)return FALSE;
        switch(LOWORD(w)) {
            case STASH_DROP_FILES:
                if(HIWORD(w)==LBN_SELCHANGE)set(h,DISCARD_SCOPE,self->detail);
                return TRUE;
            case FILE_COPY_RELATIVE:self->copy(h);return TRUE;
            case IDOK:case IDCANCEL:EndDialog(h,LOWORD(w));return TRUE;
        }
        return FALSE;
    }
};
bool confirmStashDrop(HWND h) {
    StashDrop review;
    if(!review.scope.checkout.is_object() || !review.scope.current() ||
       size_t(review.scope.file)>=review.files.entries.size()) {
        set(h,STATUS,L"无法核对搁置记录，请重新打开仓库。");return false;
    }
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(STASH_DROP_DIALOG),h,StashDrop::proc,(LPARAM)&review)!=IDOK)return false;
    if(review.scope.current())return true;
    set(h,STATUS,L"工作区或所选记录已变化，未丢弃。请重新核对。");return false;
}
