// The list can grow while this dialog is open. Never hold references into rows
// across a page load, or use a filtered list position as a Git history index.
bool canJumpToCommit() {
    return localMode && localLog && !localView.choosing && !desktop.busy() && !rows.empty();
}
struct CommitJump {
    struct Entry {
        std::wstring sha,title,date,credit;
        std::vector<std::wstring> tags,people;
        explicit Entry(const Json& row):sha(wide(row.value("sha",""))),title(wide(row.value("title",""))),
            date(historyDate(row)),credit(creditCaption(row)) {
            if(auto group=localView.commitTags(row))
                for(const auto& tag:*group)tags.push_back(wide(tag.value("name","")));
            for(const auto& person:commitPeople(row))people.push_back(personIdentity(person));
            if(people.empty())people.push_back(credit);
        }
    };
    struct Hit {int index,tag=-1,person=-1;};
    std::vector<Entry> entries;
    std::vector<Hit> hits;
    std::string owner=recentOwner(),path=desktop.path,compareHead=localView.compareHead;
    unsigned opened=generation,revision=desktop.revision;
    Json version=desktop.version,request=localView.historyRequest();
    int current,choice=-1;
    explicit CommitJump(int cursor):current(cursor){}
    bool valid() const {
        return canJumpToCommit() && opened==generation && revision==desktop.revision &&
            path==desktop.path && owner==recentOwner() && version==desktop.version &&
            request==localView.historyRequest() && compareHead==localView.compareHead;
    }
    int selectedIndex(HWND h) const {
        auto pos=size_t(send(h,ITEMS,LB_GETCURSEL));
        return pos<hits.size()?hits[pos].index:-1;
    }
    static int find(const std::wstring& value,const std::wstring& query) {
        return FindStringOrdinal(FIND_FROMSTART,value.c_str(),int(value.size()),query.c_str(),int(query.size()),TRUE);
    }
    // Exact subjects, tags and SHA prefixes come first. Keep Git order within each group.
    void match(const std::wstring& query) {
        hits.clear();
        std::vector<Hit> partial;
        for(int i=0;i<int(entries.size());++i) {
            const auto& entry=entries[i];
            Hit hit{i};
            if(query.empty()){hits.push_back(hit);continue;}
            bool exact=find(entry.sha,query)==0;
            bool subject=find(entry.title,query)>=0;
            for(int j=0;j<int(entry.tags.size());++j)if(find(entry.tags[j],query)>=0) {
                hit.tag=j;
                if(entry.tags[j].size()==query.size()){exact=true;break;}
            }
            for(int j=0;j<int(entry.people.size());++j)if(find(entry.people[j],query)>=0){hit.person=j;break;}
            if(exact || (subject && entry.title.size()==query.size()))hits.push_back(hit);
            else if(subject || hit.tag>=0 || hit.person>=0)partial.push_back(hit);
        }
        hits.insert(hits.end(),partial.begin(),partial.end());
    }
    void update(HWND h) const {
        bool loading=desktop.older.valid(),more=localView.more;
        set(h,RANGE_COUNT,L"匹配 "+displayCount(hits.size())+L"   /   已加载 "+displayCount(entries.size()));
        set(h,RANGE_MORE,loading?L"正在加载…":L"加载更多");
        enabled(h,RANGE_MORE,more && !loading);
        ShowWindow(GetDlgItem(h,RANGE_MORE),more?SW_SHOWNA:SW_HIDE);
        set(h,OPT_EMPTY,more || desktop.historyPageFailed?L"已加载的提交中没有匹配项。":L"当前范围内没有匹配的提交。");
        set(h,INFO,desktop.historyPageFailed?L"读取中断，请关闭窗口并按 F5 刷新历史记录。":
            loading?L"正在读取更早的本地提交…":more?L"还有更早的提交，加载更多可继续查找。":L"↑ ↓ 选择    Enter 定位    Esc 取消");
        enabled(h,RANGE_COPY,!hits.empty());enabled(h,IDOK,!hits.empty());
        if(loading)SetTimer(h,1,50,nullptr);
        else KillTimer(h,1);
    }
    void filter(HWND h,bool append=false) {
        auto query=trimCommitField(text(h,QUERY));
        int before=append?selectedIndex(h):query.empty()?current:-1;
        int top=int(send(h,ITEMS,LB_GETTOPINDEX));
        entries.reserve(rows.size());
        while(entries.size()<rows.size())entries.emplace_back(rows.at(entries.size()));
        send(h,ITEMS,WM_SETREDRAW,FALSE);send(h,ITEMS,LB_RESETCONTENT);
        match(query);
        send(h,ITEMS,LB_INITSTORAGE,hits.size(),0);
        int focus=0;
        for(int i=0;i<int(hits.size());++i) {
            auto& hit=hits[i];
            if(hit.index==before)focus=i;
            auto& entry=entries[hit.index];
            auto name=subjectLabel(entry.title)+L"    "+entry.sha+L"    "+entry.credit;
            if(hit.tag>=0)name+=L"    "+entry.tags[hit.tag];
            if(send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)name.c_str())!=i){hits.resize(i);break;}
        }
        if(!hits.empty()) {
            if(append && before>=0)send(h,ITEMS,LB_SETTOPINDEX,std::max(0,top));
            send(h,ITEMS,LB_SETCURSEL,size_t(focus)<hits.size()?focus:0);
        }
        send(h,ITEMS,WM_SETREDRAW,TRUE);
        ShowWindow(GetDlgItem(h,ITEMS),hits.empty()?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),hits.empty()?SW_SHOWNA:SW_HIDE);
        update(h);
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_ERASE|RDW_INVALIDATE);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        auto u=[&](int n){return px(h,n);};
        auto r=d.rcItem;auto dc=d.hDC;
        bool picked=(d.itemState&ODS_SELECTED)!=0,focus=picked && GetFocus()==d.hwndItem;
        fill(dc,r,focus?blue:picked?highlight:surface);
        if(d.itemID>=hits.size())return;
        auto hit=hits[d.itemID];
        const auto& entry=entries[hit.index];
        int mid=(r.top+r.bottom)/2,left=r.left+u(12),right=r.right-u(12);
        if(picked)fill(dc,{r.left,r.top,r.left+u(3),r.bottom},blue);
        else fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
        auto detail=focus?white:muted;
        auto when=hit.index==current?std::wstring(L"当前位置"):entry.date;
        int edge=right-labelWidth(dc,when,smallFont);
        label(dc,{edge,r.top+u(3),right,mid},when,smallFont,!focus && hit.index==current?accent:detail);
        label(dc,{left,r.top+u(3),edge-u(10),mid},subjectLabel(entry.title),compactBold,focus?white:ink);
        if(!entry.tags.empty()) {
            const auto& tag=entry.tags[hit.tag<0?0:hit.tag];
            int width=std::min((right-left)/2,labelWidth(dc,tag,compactFont));
            label(dc,{right-width,mid,right,r.bottom-u(3)},tag,compactFont,focus?white:accent);
            right-=width+u(12);
        }
        const auto& person=hit.person<0?entry.credit:entry.people[hit.person];
        label(dc,{left,mid,right,r.bottom-u(3)},entry.sha.substr(0,8)+L"    "+person,compactFont,detail);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<CommitJump*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_MEASUREITEM && w==ITEMS) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,48);return TRUE;
        }
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<CommitJump*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            for(int id:{QUERY,ITEMS})SetWindowSubclass(GetDlgItem(h,id),FileJump::keys,1,'J');
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            for(int id:{INFO,RANGE_COUNT,OPT_EMPTY})send(h,id,WM_SETFONT,(WPARAM)compactFont,TRUE);
            auto scope=localView.comparing()?(localView.incoming?L"落后于 ":L"领先于 ")+wide(localView.compare)
                :wide(desktop.version.value("branch",""));
            set(h,HEADING,scope.empty()?L"当前历史":scope);
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"输入提交摘要、姓名、邮箱、标签或 SHA 前缀");
            fitDialogRows(h,ITEMS,std::max<size_t>(3,rows.size()));
            RECT r{};GetWindowRect(GetDlgItem(h,ITEMS),&r);MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
            MoveWindow(GetDlgItem(h,OPT_EMPTY),r.left,r.top,r.right-r.left,r.bottom-r.top,FALSE);
            self->filter(h);SetFocus(GetDlgItem(h,QUERY));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg==WM_DRAWITEM && w==ITEMS){self->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
        if(msg==WM_TIMER && w==1) {
            if(!self->valid()){EndDialog(h,IDCANCEL);return TRUE;}
            desktop.pollOlder(GetParent(h));
            if(!desktop.older.valid())self->filter(h,true);
            return TRUE;
        }
        if(msg!=WM_COMMAND)return FALSE;
        if(LOWORD(w)==IDCANCEL || !self->valid()){EndDialog(h,IDCANCEL);return TRUE;}
        switch(LOWORD(w)) {
            case QUERY:if(HIWORD(w)==EN_CHANGE)self->filter(h);return TRUE;
            case RANGE_MORE:
                SetFocus(GetDlgItem(h,QUERY));
                desktop.loadOlder(GetParent(h),true);self->update(h);return TRUE;
            case RANGE_COPY:
                if(int i=self->selectedIndex(h);i>=0)
                    set(h,INFO,Reader::copyUnicode(h,self->entries[i].sha)?L"已复制完整提交 ID":L"无法写入剪贴板，请重试。");
                return TRUE;
            case IDOK:
                self->choice=self->selectedIndex(h);
                if(self->choice>=0)EndDialog(h,IDOK);
                return TRUE;
        }
        return FALSE;
    }
};
void jumpToCommit(HWND h) {
    if(!canJumpToCommit())return;
    CommitJump picker(int(send(h,ITEMS,LB_GETCURSEL)));
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(LOG_JUMP_DIALOG),h,CommitJump::proc,(LPARAM)&picker)!=IDOK)return;
    int index=picker.choice;
    if(!picker.valid() || size_t(index)>=rows.size() || size_t(index)>=picker.entries.size() ||
       picker.current!=send(h,ITEMS,LB_GETCURSEL) || wide(rows.at(index).value("sha",""))!=picker.entries[index].sha)return;
    auto list=GetDlgItem(h,ITEMS);
    SetFocus(list);
    if(!localView.commits.multiple() && index==picker.current)return;
    RECT client{};GetClientRect(list,&client);
    int top=int(send(h,ITEMS,LB_GETTOPINDEX));
    int page=std::max(1,int(client.bottom)/std::max(1,int(send(h,ITEMS,LB_GETITEMHEIGHT))));
    desktop.selectCommits(h,index,{},index);
    // Preserve the viewport for nearby results. Distant jumps need context
    // on both sides of the target, especially when comparing branches.
    if(index<top || index>=top+page)send(h,ITEMS,LB_SETTOPINDEX,std::max(0,index-page/2));
}
