// Measure the same text that the native buttons paint. Keep the author and
// commit ID together. Move the statistics and tags below them when necessary.
struct HistoryMeta {
    int left=0,people=0,copy=0,gap=0,counts=0,tags=0,extra=0;
    RECT stats{};
    void measure(HWND h,int split,int width) {
        *this={};
        if(rows.empty() || localView.commits.multiple())return;
        auto u=[&](int n){return px(h,n);};
        auto dc=GetDC(h);
        auto& f=uiFonts(h);
        auto& meta=localView.summary;
        left=split+u(8);
        gap=u(8);
        int available=std::max(0,width-left-u(12));
        int avatars=u(29+18*std::max(0,std::min(3,int(meta.people.size()))-1));
        int name=labelWidth(dc,meta.author,f.compactFont);
        int date=labelWidth(dc,meta.when,f.smallFont)+u(10);
        copy=u(49)+labelWidth(dc,wide(meta.sha.substr(0,8)),f.mono);
        if(meta.totals.is_object()) {
            auto added=meta.totals.value("added",0ULL),removed=meta.totals.value("removed",0ULL);
            if(added || removed)counts=labelWidth(dc,L"+"+displayCount(added),f.compactBold)+
                labelWidth(dc,L"−"+displayCount(removed),f.compactBold)+u(8);
        }
        if(!localView.tagTitle.empty())tags=std::min(u(218),tagWidth(h,dc,localView.tagTitle));
        ReleaseDC(h,dc);
        int rest=(counts?counts+gap:0)+(tags?tags+gap:0);
        int room=available-copy-gap;
        if(rest && room-rest<avatars+std::min(name,u(80))+date)extra=u(25);
        if(!extra)room-=rest;
        else if(tags)tags=std::min(tags,std::max(0,available-counts-gap-u(4)));
        people=std::clamp(avatars+name+date,0,std::max(0,room));
    }
    void layout(HWND h,int bottom,const auto& place,const auto& hide) {
        auto u=[&](int n){return px(h,n);};
        int y=bottom-u(30)-extra,height=u(22);
        if(people>=u(20))place(LOG_PEOPLE,left,y,people,height);
        else hide(LOG_PEOPLE);
        int x=left+people+gap;
        place(LOG_COPY,x,y,copy,height);
        x=extra?left+u(4):x+copy+gap;
        y+=extra;
        if(counts) {
            stats={x,y,x+counts,y+height};
            x+=counts+gap;
        }
        if(tags)place(LOG_TAGS,x,y,tags,height);
        else hide(LOG_TAGS);
    }
} historyMeta;
