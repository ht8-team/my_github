// Desktop owns the native list cursor. The range is always ordered by the
// displayed history, independent of click order or keyboard direction.
void selectCommits(HWND h,int focus,std::set<int> selected,int anchor) {
    if(!localLog || busy() || size_t(focus)>=rows.size())return;
    historyDrag.cancel(h);queuedDrop=nullptr;queuedTag.reset();
    if(deferred==LOG_REORDER || deferred==LOG_PICK || deferred==LOG_SQUASH || deferred==LOG_UNDO_REWRITE)deferred=0;
    squashAnchor.clear();
    if(selected.size()<2)selected.clear();
    localView.commits={std::move(selected),anchor};
    send(h,ITEMS,LB_SETCURSEL,focus);
    InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);
    fileIndex=0;
    localView.files=Json::array();
    localView.summary={};localView.expanded=false;
    send(h,LOG_FILES,LB_RESETCONTENT);
    preview(h);
    arrange(h);
}
void selectLoadedCommits(HWND h) {
    int current=int(send(h,ITEMS,LB_GETCURSEL));
    if(!localLog || localView.choosing || busy() || size_t(current)>=rows.size())return;
    std::set<int> indices;
    for(int i=0;i<int(rows.size());++i)indices.insert(i);
    int anchor=localView.commits.anchor;
    selectCommits(h,current,std::move(indices),anchor<0?current:anchor);
}
void fillCommitRange(HWND h) {
    const auto& indices=localView.commits.rows;
    if(!localLog || localView.commits.contiguous() || busy())return;
    std::set<int> filled;
    for(int i=*indices.begin();i<=*indices.rbegin();++i)filled.insert(i);
    SetFocus(GetDlgItem(h,ITEMS));
    selectCommits(h,*indices.rbegin(),std::move(filled),*indices.begin());
}
void copyCommits(HWND h) const {
    if(!localLog || size_t(cursor)>=rows.size())return;
    Reader copy;
    auto& selection=localView.commits;
    if(!selection.multiple()) {
        copy.original=rows.at(cursor).value("sha","");
        copy.copy(h,L"已复制提交 ID");return;
    }
    for(int index:selection.rows) {
        if(!copy.original.empty())copy.original+="\r\n";
        copy.original+=rows.at(index).value("sha","");
    }
    copy.copy(h,(L"已复制 "+displayCount(selection.rows.size())+L" 个提交 ID").c_str());
}
void rangeSummary(HWND h) const {
    const auto& selected=localView.commits;
    auto& summary=localView.summary;
    const auto& info=summary.rangeInfo;
    auto count=displayCount(selected.rows.size());
    auto first=wide(rows.at(*selected.rows.rbegin()).value("sha","").substr(0,8));
    auto last=wide(summary.sha.substr(0,8));
    auto title=L"已选 "+count+L" 个提交";
    std::wstring detail;
    auto& excluded=summary.excluded;
    if(info.is_object()) {
        for(const auto& id:info.at("excluded"))excluded.insert(id.get<std::string>());
        for(const auto& id:info.at("extraIds"))summary.extras.insert(id.get<std::string>());
        auto extra=summary.extras.size();
        set(h,LOG_INCLUDED,L"计入 "+displayCount(selected.rows.size()-excluded.size()+extra));
        set(h,LOG_EXCLUDED,L"未计入 "+displayCount(excluded.size()));
        auto base=info.value("base","");
        detail=L"比较基准    "+(base.empty()?std::wstring(L"空树"):wide(base.substr(0,8)))+L"  →  "+last+L"\r\n";
        if(extra)title+=L"    ·    另含 "+displayCount(extra)+L" 个提交";
    } else if(!selected.contiguous())title+=L"    ·    选择不连续";
    set(h,HEADING,title);
    summary.author=first+L"  →  "+last;
    summary.when=selected.contiguous()?L"合计变更":L"未比较";
    set(h,LOG_COPY,L"复制 "+count+L" 个提交 ID");
    for(int i:selected.rows) {
        const auto& row=rows.at(i);
        auto id=row.value("sha","");
        if(excluded.contains(id))detail+=L"[不在范围内]  ";
        detail+=wide(id.substr(0,8))+L"    "+creditCaption(row)+L"    "+historySubject(row)+L"\r\n";
    }
    commitLinks.display(h,std::move(detail));
    InvalidateRect(GetDlgItem(h,LOG_COPY),nullptr,FALSE);
}
