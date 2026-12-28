// Native, virtual list. The two columns count original and updated lines
// independently across hunks. Binary, mode-only and truncated patches keep a label.
struct PatchView {
    struct Line {int oldLine,newLine;wchar_t kind;std::wstring value;
        int key=0;
        bool included=false;
    };
    std::vector<Line> lines;
    std::string preview;
    std::vector<int> headers;
    int total=0,checked=0,anchor=-1,dragStart=-1,dragEnd=-1;
    bool adding=false;
    bool partial() const {return checked>0 && checked<total;}
    bool inDrag(int row) const {
        return dragStart>=0 && row>=std::min(dragStart,dragEnd) && row<=std::max(dragStart,dragEnd);
    }
    bool changeRange(int first,int last,bool include) {
        if(first>last)std::swap(first,last);
        if(first<0 || size_t(last)>=lines.size())return false;
        int before=checked;
        for(int i=first;i<=last;++i) {
            auto& line=lines[i];
            if(line.key && line.included!=include) {
                line.included=include;
                checked+=include?1:-1;
            }
        }
        return before!=checked;
    }
    bool toggle(int row,bool extend) {
        if(!total || size_t(row)>=lines.size())return false;
        if(lines[row].kind==L'@') {
            int end=row;
            bool all=true;
            while(size_t(end+1)<lines.size() && lines[end+1].kind!=L'@') {
                auto& line=lines[++end];
                if(line.key && !line.included)all=false;
            }
            anchor=-1;
            return changeRange(row,end,!all);
        }
        if(!lines[row].key)return false;
        if(!extend || anchor<0)anchor=row;
        return changeRange(anchor,row,!lines[row].included);
    }
    std::vector<int> picked() const {
        std::vector<int> keys;
        keys.reserve(checked);
        for(const auto& line:lines)if(line.key && line.included)keys.push_back(line.key);
        return keys;
    }
    void restore(bool all,const LineChoice* part=nullptr) {
        std::set<int> selectedKeys;
        if(part)selectedKeys.insert(part->keys.begin(),part->keys.end());
        checked=0;
        for(auto& line:lines)if(line.key) {
            line.included=part?selectedKeys.contains(line.key):all;
            if(line.included)++checked;
        }
    }
    int selected(HWND h) const {
        int line=int(send(h,PATCH_VIEW,LB_GETCURSEL));
        return int(std::upper_bound(headers.begin(),headers.end(),line)-headers.begin())-1;
    }
    void load(HWND h,const std::string& raw,int hunks=0,const Json& keys=Json::array()) {
        if(dragStart>=0 && GetCapture()==GetDlgItem(h,PATCH_VIEW))ReleaseCapture();
        total=checked=0;anchor=dragStart=dragEnd=-1;
        preview.clear();headers.clear();
        lines.clear();
        int before=0,after=0;
        bool inHunk=false;
        size_t longest=0;
        auto content=normalize(raw);
        for(size_t pos=0;pos<content.size();) {
            auto end=content.find(L'\r',pos);
            auto value=content.substr(pos,end-pos);
            pos=end==std::wstring::npos?content.size():end+1;
            int a=0,b=0;
            wchar_t kind=0;
            if(value.starts_with(L"diff --git ")) {
                inHunk=false;
                continue;
            } else if(value.starts_with(L"@@ -")) {
                auto plus=value.find(L'+');
                if(plus!=std::wstring::npos) {
                    before=_wtoi(value.c_str()+4);after=_wtoi(value.c_str()+plus+1);
                    inHunk=true;kind=L'@';headers.push_back(int(lines.size()));
                }
            } else if(!inHunk && (value.starts_with(L"index ") || value.starts_with(L"--- ") ||
                     value.starts_with(L"+++ ")))continue;
            else if(inHunk && !value.empty() && wcschr(L"+- ",value[0])) {
                kind=value.front();
                if(kind!=L'+')a=before++;
                if(kind!=L'-')b=after++;
                value.erase(0,1);
            }
            for(size_t t=0;(t=value.find(L'\t',t))!=std::wstring::npos;t+=4)value.replace(t,1,L"    ");
            longest=std::max(longest,value.size());
            lines.push_back({a,b,kind,std::move(value)});
        }
        if(!keys.empty()) {
            std::vector<int> observed;
            for(auto& line:lines) {
                if(line.kind==L'+')line.key=line.newLine;
                if(line.kind==L'-')line.key=-line.oldLine;
                if(line.key)observed.push_back(line.key);
            }
            // Rich Edit normalization must never move a selectable line.
            if(keys==Json(observed)) {total=int(observed.size());preview=raw;}
            else for(auto& line:lines)line.key=0;
        }
        if(hunks>0 && int(headers.size())==hunks)preview=raw;
        else headers.clear();
        send(h,PATCH_VIEW,LB_SETCOUNT,lines.size());
        send(h,PATCH_VIEW,LB_SETCURSEL,headers.empty()?(total?0:-1):headers.front());
        send(h,PATCH_VIEW,LB_SETHORIZONTALEXTENT,px(h,(total?164:144)+int(longest)*9));
        send(h,PATCH_VIEW,LB_SETTOPINDEX,0);
        InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,TRUE);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& item) const {
        if(item.itemID>=lines.size())return;
        auto& line=lines[item.itemID];
        auto r=item.rcItem;
        auto dc=item.hDC;
        auto x=[&](int n){return r.left+px(h,n);};
        bool plus=line.kind==L'+',minus=line.kind==L'-',file=line.kind==L'f',hunk=line.kind==L'@';
        auto bg=plus?(dark?RGB(19,55,35):RGB(218,251,225)):minus?(dark?RGB(72,27,35):RGB(255,235,233)):
            file?canvas:hunk?highlight:surface;
        fill(dc,r,bg);
        if(file) {
            glyph(dc,REPOSITORY,x(13),r.top+px(h,3),px(h,16),muted);
            label(dc,{x(39),r.top,r.right,r.bottom},line.value,bodyFont,ink);
        } else {
            int inset=total?20:0;
            bool included=line.key && (inDrag(int(item.itemID))?adding:line.included);
            if(line.key) {
                auto shade=plus?(dark?RGB(26,71,47):RGB(186,242,201)):(dark?RGB(93,37,46):RGB(255,213,209));
                fill(dc,{r.left,r.top,x(91+inset),r.bottom},included?blue:shade);
                if(included) {
                    int mid=(r.top+r.bottom)/2;
                    Gdiplus::Graphics g(dc);
                    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    Gdiplus::Pen mark(rgb(white),1.7f);
                    g.DrawLine(&mark,x(6),mid,x(10),mid+px(h,4));
                    g.DrawLine(&mark,x(10),mid+px(h,4),x(17),mid-px(h,4));
                } else fill(dc,{x(9),r.top+px(h,7),x(14),r.top+px(h,12)},muted);
            }
            if(hunk && total)label(dc,{x(4),r.top,x(91+inset),r.bottom},L"选择整块",compactFont,accent,DT_CENTER);
            auto number=[&](int n,int end) {
                if(n)label(dc,{x(end-40),r.top,x(end),r.bottom},std::to_wstring(n),mono,included?white:muted,DT_RIGHT);
            };
            number(line.oldLine,40+inset);number(line.newLine,85+inset);
            fill(dc,{x(91+inset),r.top,x(91+inset)+1,r.bottom},border());
            if(plus || minus)label(dc,{x(100+inset),r.top,x(117+inset),r.bottom},plus?L"+":L"−",mono,ink);
            label(dc,{x((hunk?100:118)+inset),r.top,r.right,r.bottom},line.value,mono,hunk?accent:ink);
        }
        if(!headers.empty() && (item.itemState&ODS_SELECTED))fill(dc,{r.left,r.top,x(3),r.bottom},blue);
        if(item.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    }
} patchView;
