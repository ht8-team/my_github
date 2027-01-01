// All offsets are UTF-16 positions in the original, unshortened label.
// Measure the final run, including the two possible ellipses, using the
// same font fallback and flags that will be used for painting.
struct MatchLabel {
    std::wstring text;
    int first=0,last=0;
    bool leading=false;
    static constexpr UINT flags=DT_SINGLELINE|DT_NOPREFIX;
    static int width(HDC dc,std::wstring_view value) {
        if(value.empty())return 0;
        RECT bounds{};
        return DrawTextW(dc,value.data(),int(value.size()),&bounds,flags|DT_CALCRECT)?int(bounds.right):INT_MAX;
    }
    static void paint(HDC dc,RECT box,std::wstring_view value,COLORREF color) {
        // The fitted run already includes any ellipses. Applying
        // DT_END_ELLIPSIS again can replace its final characters.
        if(value.empty())return;
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
        DrawTextW(dc,value.data(),int(value.size()),&box,flags|DT_VCENTER);
    }
    int position(int source) const {
        return std::clamp(source,first,last)-first+int(leading);
    }
    static MatchLabel fit(HDC dc,const std::wstring& value,int room,const ChangeList::Spans& hits) {
        if(room<=0 || value.empty())return {};
        int size=int(value.size());
        if(width(dc,value)<=room)return {value,0,size};
        if(hits.empty())return {};
        auto [start,stop]=hits.front();
        if(start<0 || start>=stop || stop>size || hits.back().second>size)return {};
        auto candidate=[&](int a,int b) {
            if(a>0 && IS_LOW_SURROGATE(value[a]))--a;
            if(b<size && IS_LOW_SURROGATE(value[b]))++b;
            auto text=value.substr(a,b-a);
            if(a)text.insert(text.begin(),L'…');
            if(b<size)text+=L'…';
            return MatchLabel{std::move(text),a,b,a!=0};
        };
        // Keep all nearby fuzzy hits together. When the gap is too wide,
        // keep the first contiguous match and as much context as fits.
        int end=hits.back().second;
        if(end!=stop && width(dc,candidate(start,end).text)>room)end=stop;
        auto best=candidate(start,end);
        bool partial=width(dc,best.text)>room;
        if(partial) {
            auto match=value.substr(start,end-start);
            if(width(dc,match)<=room)return {std::move(match),start,end};
            best={};
        }
        int low=1,high=partial?end-start:size-(end-start);
        while(low<=high) {
            int extra=low+(high-low)/2;
            int left=partial?start:std::clamp(start-extra/2,0,size-(end-start)-extra);
            auto run=candidate(left,partial?start+extra:left+end-start+extra);
            if(width(dc,run.text)<=room){best=std::move(run);low=extra+1;}
            else high=extra-1;
        }
        return best;
    }
};

void drawHits(HDC dc,RECT box,const std::wstring& value,HFONT font,COLORREF color,bool active,
              const ChangeList::Spans& hits) {
    if(hits.empty()){label(dc,box,value,font,color);return;}
    int saved=SaveDC(dc);
    if(!saved){label(dc,box,value,font,color);return;}
    SelectObject(dc,font);
    auto run=MatchLabel::fit(dc,value,int(box.right-box.left),hits);
    if(!run.text.empty()) {
        MatchLabel::paint(dc,box,run.text,color);
        auto x=[&](int index) {
            int width=MatchLabel::width(dc,std::wstring_view(run.text).substr(0,run.position(index)));
            return box.left+std::min(width,int(box.right-box.left));
        };
        for(auto [a,b]:hits) {
            if(a>=run.last)break;
            if(b<=run.first)continue;
            RECT mark{x(a),box.top,x(b),box.bottom};
            int clip=SaveDC(dc);
            if(!clip)break;
            IntersectClipRect(dc,mark.left,mark.top,std::min(mark.right,box.right),mark.bottom);
            fill(dc,mark,active?RGB(8,70,145):dark?RGB(109,83,25):RGB(255,231,153));
            MatchLabel::paint(dc,box,run.text,active?white:ink);
            RestoreDC(dc,clip);
        }
    }
    RestoreDC(dc,saved);
}
