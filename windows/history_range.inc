// Desktop owns the native list cursor. The range is always ordered by the
// displayed history, independent of click order or keyboard direction.
void selectCommits(HWND h,int focus,std::set<int> selected,int anchor) {
    if(!localLog || busy() || size_t(focus)>=rows.size())return;
    historyDrag.cancel(h);queuedDrop=nullptr;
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
    copy.copy(h,(L"已复制 "+std::to_wstring(selection.rows.size())+L" 个提交 ID").c_str());
}
void rangeSummary(HWND h) const {
    const auto& selected=localView.commits;
    auto& summary=localView.summary;
    const auto& info=summary.rangeInfo;
    auto count=std::to_wstring(selected.rows.size());
    auto first=wide(rows.at(*selected.rows.rbegin()).value("sha","").substr(0,8));
    auto last=wide(summary.sha.substr(0,8));
    auto title=L"已选 "+count+L" 个提交";
    std::wstring detail;
    std::set<std::string> excluded;
    if(info.is_object()) {
        for(const auto& id:info.at("excluded"))excluded.insert(id.get<std::string>());
        auto extra=info.value("extra",size_t{});
        auto base=info.value("base","");
        detail=L"比较基准    "+(base.empty()?std::wstring(L"空树"):wide(base.substr(0,8)))+L"  →  "+last+L"\r\n";
        if(!excluded.empty())title+=L"    ·    "+std::to_wstring(excluded.size())+L" 个不在范围内";
        if(extra)title+=L"    ·    另含 "+std::to_wstring(extra)+L" 个提交";
    } else if(!selected.contiguous())title+=L"    ·    选择不连续";
    set(h,HEADING,title);
    summary.author=first+L"  →  "+last;
    summary.when=selected.contiguous()?L"合计变更":L"未比较";
    set(h,LOG_COPY,L"复制 "+count+L" 个提交 ID");
    for(int i:selected.rows) {
        const auto& row=rows.at(i);
        auto id=row.value("sha","");
        if(excluded.contains(id))detail+=L"[不在范围内]  ";
        detail+=wide(id.substr(0,8))+L"    "+wide(row.value("author",""))+L"    "+wide(row.value("title",""))+L"\r\n";
    }
    set(h,LOG_MESSAGE,detail);
    InvalidateRect(GetDlgItem(h,LOG_COPY),nullptr,FALSE);
}
