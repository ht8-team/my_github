// Native, virtual list. The two columns count original and updated lines
// independently across hunks. Binary, mode-only and truncated patches keep a label.
struct PatchView {
    struct Line {int oldLine,newLine;wchar_t kind;std::wstring value;};
    std::vector<Line> lines;
    void load(HWND h,const std::string& raw) {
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
                auto name=value.rfind(L" b/");
                if(name!=std::wstring::npos)value.erase(0,name+3);
                kind=L'f';
            } else if(value.starts_with(L"@@ -")) {
                auto plus=value.find(L'+');
                if(plus!=std::wstring::npos) {
                    before=_wtoi(value.c_str()+4);after=_wtoi(value.c_str()+plus+1);
                    inHunk=true;kind=L'@';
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
        send(h,PATCH_VIEW,LB_SETCOUNT,lines.size());
        send(h,PATCH_VIEW,LB_SETHORIZONTALEXTENT,px(h,144+int(longest)*9));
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
            auto number=[&](int n,int end) {
                if(n)label(dc,{x(end-48),r.top,x(end),r.bottom},std::to_wstring(n),mono,muted,DT_RIGHT);
            };
            number(line.oldLine,48);number(line.newLine,102);
            fill(dc,{x(110),r.top,x(110)+1,r.bottom},border());
            if(plus || minus)label(dc,{x(119),r.top,x(138),r.bottom},plus?L"+":L"−",mono,ink);
            label(dc,{x(hunk?119:140),r.top,r.right,r.bottom},line.value,mono,hunk?accent:ink);
        }
        if(item.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    }
} patchView;
