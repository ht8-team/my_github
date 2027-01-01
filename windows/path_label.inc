// Only the display text is shortened. The two retained spans still refer to
// offsets in the full Git path used by search, clipboard and file actions.
struct PathLabel {
    std::wstring text;
    int prefix=0,suffix=0,directory=0;
    int displayIndex(int source) const {
        return source<prefix?source:source<suffix?-1:prefix+1+source-suffix;
    }
};
template<class Measure>
PathLabel fitSeparatedLabel(std::wstring name,wchar_t separator,int room,Measure width) {
    int count=int(name.size()),base=int(name.rfind(separator)+1);
    if(room<=0 || !count)return {};
    if(width(name)<=room)return {std::move(name),count,count,base};
    if(width(L"…")>room)return {};
    // Prefer an intact basename and the beginning of its directory. If the
    // basename is too wide, keep both ends so the extension stays visible.
    bool directory=base && width(L"…"+name.substr(base-1))<=room;
    auto candidate=[&](int keep) {
        int left=directory?keep:keep/2;
        int right=directory?base-1:count-(keep-left);
        if(left>0 && IS_HIGH_SURROGATE(name[left-1]))--left;
        if(right<count && IS_LOW_SURROGATE(name[right]))++right;
        int dir=directory?left+2:base>right?left+1+base-right:std::min(left,base);
        return PathLabel{name.substr(0,left)+L"…"+name.substr(right),left,right,dir};
    };
    int lo=0,hi=directory?base-1:count-1;
    while(lo<hi) {
        int mid=(lo+hi+1)/2;
        if(width(candidate(mid).text)<=room)lo=mid;
        else hi=mid-1;
    }
    return candidate(lo);
}
PathLabel fitPath(HDC dc,std::wstring name,HFONT font,int room) {
    std::replace(name.begin(),name.end(),L'/',L'\\');
    return fitSeparatedLabel(std::move(name),L'\\',room,[&](const std::wstring& value) {
        return labelWidth(dc,value,font);
    });
}
// Select the final font before fitting. Git refs retain their own slash
// glyphs, which can be wider than Windows path separators.
std::wstring fitBranchLabel(HDC dc,const std::wstring& name,int room) {
    return fitSeparatedLabel(name,L'/',room,[&](std::wstring_view value) {
        return MatchLabel::width(dc,value);
    }).text;
}
void branchLabel(HDC dc,RECT box,const std::wstring& name,HFONT font,COLORREF fg) {
    auto previous=SelectObject(dc,font);
    auto shown=fitBranchLabel(dc,name,int(box.right-box.left));
    MatchLabel::paint(dc,box,shown,fg);
    SelectObject(dc,previous);
}
void pathLabel(HDC dc,RECT box,const std::wstring& name,COLORREF fg,COLORREF secondary,HFONT font,
               HWND h=nullptr,int index=-1,bool selected=false,const ChangeList& matches=changeList) {
    auto path=fitPath(dc,name,font,int(box.right-box.left));
    if(path.text.empty())return;
    if(h && !matches.query.empty() && size_t(index)<matches.paths.size()) {
        ChangeList::Spans hits;
        matches.rank(matches.paths[index],&hits);
        // A compact path normally retains its basename. When that would
        // hide a search hit, show the matching directory or filename span.
        if(path.suffix>path.prefix && std::any_of(hits.begin(),hits.end(),[&](auto hit) {
            return hit.first<path.suffix && hit.second>path.prefix;
        }) && ChangeList::fold(name)==matches.paths[index]) {
            auto display=name;
            std::replace(display.begin(),display.end(),L'/',L'\\');
            box.top+=px(h,5);box.bottom-=px(h,5);
            drawHits(dc,box,display,font,fg,selected,hits);
            return;
        }
        auto bg=selected?RGB(8,70,145):dark?RGB(109,83,25):RGB(255,231,153);
        std::vector<int> ends(path.text.size());
        auto previous=SelectObject(dc,font);
        SIZE size{};
        bool measured=GetTextExtentExPointW(dc,path.text.data(),int(path.text.size()),INT_MAX,nullptr,ends.data(),&size);
        SelectObject(dc,previous);
        if(measured)for(auto [start,stop]:hits) {
            for(int i=start;i<stop;++i) {
                auto at=path.displayIndex(i);
                if(size_t(at)>=ends.size())continue;
                int left=at?ends[at-1]:0;
                fill(dc,{box.left+left,box.top+px(h,5),box.left+ends[at],box.bottom-px(h,5)},bg);
            }
        }
    }
    if(path.directory) {
        auto dir=path.text.substr(0,path.directory);
        int width=labelWidth(dc,dir,font);
        label(dc,{box.left,box.top,box.left+width,box.bottom},dir,font,secondary);
        box.left+=width;
    }
    label(dc,box,path.text.substr(path.directory),font,fg);
}
