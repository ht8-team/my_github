void ConflictNotice::sync(HWND h,const Json& version) {
    auto previous=caption.text();
    if(active()) {
        bool rebase=localView.externalRebase();
        const auto& source=localView.externalSequence()?localView.externalStep():version;
        caption={rebase?L"继续变基 ":localView.externalPick()?L"拣选到 ":L"合并到 ",wide(source.value("branch","")),
            L" 前还需解决 "+displayCount(localView.remaining())+L" 个冲突。"};
    } else caption={};
    auto next=caption.text();
    if(previous==next)return;
    auto info=GetDlgItem(h,CONFLICT_NOTICE);
    if(listTips.list==info)listTips.clear();
    set(h,CONFLICT_NOTICE,next);
    NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,info,OBJID_CLIENT,CHILDID_SELF);
}

std::pair<int,int> ConflictNotice::widths(HWND h,int width) const {
    // Keep the link next to the message and reserve it before shortening
    // a long branch name. The caption handles fitting at the current DPI.
    auto dc=GetDC(h);
    const auto& fonts=uiFonts(h);
    auto old=SelectObject(dc,fonts.compactFont);
    auto measure=[&](const std::wstring& s){return std::min(width,MatchLabel::width(dc,s));};
    int link=measure(text(h,CONFLICT_REVIEW))+px(h,18);
    int message=px(h,44)+measure(caption.lead)+measure(caption.join);
    SelectObject(dc,fonts.compactBold);
    message+=measure(caption.first);
    SelectObject(dc,old);ReleaseDC(h,dc);
    return {std::max(1,std::min(message,width-link-px(h,10))),link};
}

void ConflictNotice::draw(HWND h,const DRAWITEMSTRUCT& d,bool hot,bool hit,bool disabled) const {
    auto dc=d.hDC;auto r=d.rcItem;
    auto u=[&](int n){return px(h,n);};
    if(d.CtlID==CONFLICT_NOTICE) {
        fill(dc,r,surface);
        glyph(dc,CONFLICT_NOTICE,u(14),(r.bottom-u(18))/2,u(18),dark?RGB(227,179,65):RGB(154,103,0));
        caption.draw(h,dc,{u(42),0,r.right,r.bottom});
    } else {
        fill(dc,r,!disabled && (hot || hit)?highlight:surface);
        label(dc,r,text(h,CONFLICT_REVIEW),uiFonts(h).compactFont,disabled?muted:accent,DT_CENTER);
    }
}
