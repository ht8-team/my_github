// Reserve the action buttons first. If the subject would be shortened next
// to them, move it below the actions and give it the entire sidebar width.
struct RecentCommit {
    int height=0,captionWidth=0,subjectWidth=0,lineHeight=0;
    bool stacked=false;
    std::wstring title;
    std::string sha;
    void measure(HWND h,int split) {
        auto u=[&](int n){return px(h,n);};
        const auto& item=localView.undo;
        sha=item.value("sha","");
        title=wide(item.value("title",""));
        if(title.empty())title=L"无提交摘要";
        if(title.size()>2048) {
            title.resize(IS_HIGH_SURROGATE(title[2047])?2047:2048);
            title+=L"…";
        }
        int actions=!localView.amendSha.empty()?88:item.contains("message")?113:59;
        captionWidth=split-u(actions+16);
        auto dc=GetDC(h);
        int width=labelWidth(dc,title,uiFonts(h).compactFont);
        ReleaseDC(h,dc);
        stacked=width>captionWidth;
        subjectWidth=stacked?split-u(20):captionWidth;
        lineHeight=std::max(u(21),uiFonts(h).metrics.compact+u(2));
        height=stacked?u(32)+lineHeight:std::max(u(47),2*lineHeight+u(4));
        auto name=L"在历史记录中查看 "+wide(sha.substr(0,8))+L"    "+title;
        if(text(h,LOG_RECENT)!=name) {
            set(h,LOG_RECENT,name);
            NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,GetDlgItem(h,LOG_RECENT),OBJID_CLIENT,CHILDID_SELF);
        }
    }
    template<class Place>
    void layout(HWND h,int split,int bottom,Place place) const {
        auto u=[&](int n){return px(h,n);};
        int y=bottom-height+(stacked?u(4):(height-u(25))/2);
        if(localView.amendSha.empty()) {
            place(LOG_UNDO,split-u(59),y,u(49),u(25));
            if(localView.undo.contains("message"))place(LOG_AMEND,split-u(113),y,u(49),u(25));
        } else place(LOG_AMEND,split-u(88),y,u(78),u(25));
        place(LOG_RECENT,u(6),bottom-u(2)-lineHeight,subjectWidth+u(8),lineHeight);
    }
    std::wstring caption(HWND h,HDC dc) const {
        bool editing=!localView.amendSha.empty();
        auto full=editing?L"正在修改最近提交":fetching.visible()?L"抓取中，暂停撤销":
            L"本地提交  ·  "+relativeTime(localView.undo);
        if(labelWidth(dc,full,uiFonts(h).smallFont)<=captionWidth)return full;
        return editing?L"正在修改":fetching.visible()?L"暂停撤销":L"本地提交";
    }
    bool current() const {
        return localMode && !localLog && localView.undo.is_object() && !sha.empty() && sha==localView.undo.value("sha","");
    }
} recentCommit;
