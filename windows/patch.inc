#include "diff_syntax.inc"
#include "diff_transition.inc"
// Native, virtual list. The two columns count original and updated lines
// independently across hunks. Binary, mode-only and truncated patches keep a label.
struct PatchView {
    bool independent=false,sideBySide=false,previewFind=false;
    bool& finding(){return independent?previewFind:localView.findDiff;}
    bool split() const {return independent?sideBySide:localView.splitDiff;}
    using Ending=mygh::patch_text::Ending;
    Json checkout=nullptr;
    int changedEndings=0;
    int bidi=0,currentDirection=-1;
    struct Line {int oldLine,newLine;wchar_t kind;std::wstring value;
        int key=0,group=-1;
        bool included=false;
        int firstHit=0,hitCount=0,firstMark=0,markCount=0;
        int firstSpan=0,spanCount=0,gap=-1;
        int oldFirst=0,oldCount=-1;
        Ending ending=Ending::Unknown;
        bool endingChanged=false;
        int projection=-1;
    };
    std::vector<Line> lines;
    #include "diff_stops.inc"
    #include "diff_directions.inc"
    #include "diff_context.inc"
    syntax::Language language=syntax::Language::Plain;
    std::vector<syntax::Span> spans;
    bool highlightCode=true;
    std::span<const syntax::Span> colors(const Line& line,bool right) const {
        auto all=std::span<const syntax::Span>(spans);
        if(split() && !right && line.oldCount>=0)return all.subspan(line.oldFirst,line.oldCount);
        return all.subspan(line.firstSpan,line.spanCount);
    }
    void styleLines() {
        spans.clear();
        syntax::State oldState,newState;
        std::vector<syntax::Span> run;
        int oldNumber=0,newNumber=0;
        // Folded text can establish the lexical state of a later hunk. Keep
        // its styling budget separate so it cannot crowd out the patch.
        size_t patchBudget=32768,contextBudget=16384;
        for(auto& line:lines) {
            line.firstSpan=line.spanCount=line.oldFirst=0;line.oldCount=-1;
            if(!highlightCode || language==syntax::Language::Plain)continue;
            if(line.kind!=L' ' && line.kind!=L'+' && line.kind!=L'-')continue;
            if(line.oldLine && line.oldLine!=oldNumber+1)oldState={};
            if(line.newLine && line.newLine!=newNumber+1)newState={};
            if(line.oldLine)oldNumber=line.oldLine;
            if(line.newLine)newNumber=line.newLine;
            auto& budget=line.gap>=0?contextBudget:patchBudget;
            auto record=[&](syntax::State& state,int& first,int& count) {
                syntax::scan(language,line.value,state,run);
                first=int(spans.size());count=0;
                if(run.size()>budget)return;
                count=int(run.size());budget-=run.size();
                spans.insert(spans.end(),run.begin(),run.end());
            };
            bool shared=line.kind==L' ' && oldState==newState;
            if(line.kind==L' ' && !shared)record(oldState,line.oldFirst,line.oldCount);
            record(line.kind==L'-'?oldState:newState,line.firstSpan,line.spanCount);
            if(shared)oldState=newState;
        }
    }
    void toggleColors(HWND h) {
        highlightCode=!highlightCode;
        styleLines();
        InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
    }
    // Store only lines containing tabs. Formatting must never replace the
    // original patch, change selected Git line keys or clear a partial choice.
    std::vector<std::pair<size_t,std::wstring>> tabbed;
    static std::wstring expandTabs(const std::wstring& text) {
        std::wstring out;
        out.reserve(text.size());
        for(auto c:text) {
            if(c==L'\t')out.append(preferences.tabs-out.size()%preferences.tabs,L' ');
            else out+=c;
        }
        return out;
    }
    void retab(HWND h) {
        for(auto& [i,raw]:tabbed)lines.at(i).value=expandTabs(raw);
        indexProjections();
        styleLines();arrangeRows(h,true);
        updateNotice(h);
    }
    std::string preview;
    std::vector<int> headers;
    int total=0,checked=0,anchor=-1;
    mygh::patch_text::LineDrag lineDrag;
    static constexpr UINT_PTR scrollLinesTimer=0x635;
    POINT dragPoint{};
    void endLineDrag(HWND item) {
        if(!lineDrag.active())return;
        lineDrag={};
        KillTimer(item,scrollLinesTimer);
        if(GetCapture()==item)ReleaseCapture();
        InvalidateRect(item,nullptr,FALSE);
        refreshDiffHeader(GetParent(item));
        refreshStageControls(GetParent(item));
    }
    std::vector<mygh::patch_text::ChangeGroup> groups;
    #include "diff_review.inc"
    #include "diff_rows.inc"
    #include "diff_groups.inc"
    #include "diff_text.inc"
    bool partial() const {return checked>0 && checked<total;}
    int previewCount() const {return lineDrag.projected(checked,0,int(lines.size())-1);}
    bool changeRange(int first,int last,bool include) {
        if(first>last)std::swap(first,last);
        if(first<0 || size_t(last)>=lines.size())return false;
        int before=checked;
        for(int i=first;i<=last;++i) {
            auto& line=lines[i];
            if(line.key && line.included!=include) {
                line.included=include;
                checked+=include?1:-1;
                groups[line.group].selected+=include?1:-1;
            }
        }
        return before!=checked;
    }
    void side(bool right) {rightSide=right;}
    bool toggle(int visual,bool extend) {
        int row=logical(visual,rightSide,true);
        if(!total || size_t(row)>=lines.size())return false;
        side(split() && display[visual].left!=row);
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
        anchor=-1;
        std::set<int> selectedKeys;
        if(part)selectedKeys.insert(part->keys.begin(),part->keys.end());
        checked=0;
        for(auto& group:groups)group.selected=0;
        for(auto& line:lines)if(line.key) {
            line.included=part?selectedKeys.contains(line.key):all;
            if(line.included){++checked;++groups[line.group].selected;}
        }
    }
    int selected(HWND h) const {
        int line=logical(int(send(h,PATCH_VIEW,LB_GETCURSEL)),rightSide,true);
        if(line<0 || lines[line].gap>=0)return -1;
        return int(std::upper_bound(headers.begin(),headers.end(),line)-headers.begin())-1;
    }
    DiffTransition transition;
    std::unique_ptr<DiffTransition::Frame> visibleFrame(HWND h) const {
        // Render only visible rows into an app-owned bitmap. No window or
        // screen pixels are read, even if another dialog covers the list.
        auto list=GetDlgItem(h,PATCH_VIEW);
        if(display.empty() || !IsWindowVisible(list) || IsIconic(h))return {};
        auto frame=std::make_unique<DiffTransition::Frame>();
        auto& r=frame->bounds;
        if(!GetClientRect(list,&r) || IsRectEmpty(&r) || 1LL*r.right*r.bottom>4194304)return {};
        auto client=GetDC(list);
        if(!client)return {};
        frame->dc=CreateCompatibleDC(client);
        frame->bitmap=CreateCompatibleBitmap(client,r.right,r.bottom);
        ReleaseDC(list,client);
        if(!frame->dc || !frame->bitmap)return {};
        frame->previous=SelectObject(frame->dc,frame->bitmap);
        if(!frame->previous)return {};
        fill(frame->dc,r,surface);
        SetViewportOrgEx(frame->dc,-GetScrollPos(list,SB_HORZ),0,nullptr);
        DRAWITEMSTRUCT item{};
        item.hwndItem=list;item.hDC=frame->dc;item.itemAction=ODA_DRAWENTIRE;
        int current=int(send(h,PATCH_VIEW,LB_GETCURSEL));
        for(int i=int(send(h,PATCH_VIEW,LB_GETTOPINDEX));size_t(i)<display.size();++i) {
            if(send(h,PATCH_VIEW,LB_GETITEMRECT,i,LPARAM(&item.rcItem))==LB_ERR || item.rcItem.top>=r.bottom)break;
            item.itemID=i;item.itemState=i==current?ODS_SELECTED:0;
            draw(h,item);
        }
        SetViewportOrgEx(frame->dc,0,0,nullptr);
        return frame;
    }
    void switchFile(HWND h,bool retain) {
        // Coalesced requests share the original deadline, so key repeat
        // cannot keep presenting an obsolete file indefinitely.
        if(retain && transition.deadline)return;
        resetText(GetDlgItem(h,PATCH_VIEW));
        endLineDrag(GetDlgItem(h,PATCH_VIEW));
        auto frame=retain?visibleFrame(h):nullptr;
        load(h,"");
        transition.frame=std::move(frame);
        transition.deadline=GetTickCount64()+150;
        if(finding())set(h,DIFF_COUNT,L"");
        InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
    }
    void load(HWND h,const std::string& raw,int hunks=0,const Json& keys=Json::array(),std::string_view path={},bool plain=false,const mygh::DiffContext& context={},const Json& conversion=nullptr) {
        transition.finish(h);
        lineSource={};
        checkout=conversion;
        endLineDrag(GetDlgItem(h,PATCH_VIEW));
        total=checked=0;anchor=-1;
        reviewing=false;activeEdit=-1;
        ++revision;preview.clear();headers.clear();gaps.clear();beforeFull.reset();
        groups.clear();hotGroup=-1;
        lines.clear();tabbed.clear();display.clear();rowOf.clear();hits.clear();currentHit=-1;
        int before=0,after=0;maxNumber=0;
        bool inHunk=false;
        auto content=plain?normalize(raw):wide(raw);
        std::wstring_view rest(content);
        while(!rest.empty()) {
            std::wstring value;
            auto ending=Ending::Unknown;
            if(plain) {
                auto end=rest.find(L'\r');
                value=rest.substr(0,end);
                rest.remove_prefix(end==rest.npos?rest.size():end+1);
            } else {
                auto record=mygh::patch_text::take(rest,inHunk);
                value=record.text;ending=record.ending;
            }
            int a=0,b=0;
            wchar_t kind=0;
            if(plain) {
                a=b=++after;
                if(value.starts_with(L"<<<<<<<") || value.starts_with(L"|||||||") ||
                   value.starts_with(L"=======") || value.starts_with(L">>>>>>>"))kind=L'@';
            } else if(value.starts_with(L"diff --git ")) {
                inHunk=false;
                continue;
            } else if(value.starts_with(L"@@ -")) {
                auto plus=value.find(L'+');
                if(plus!=std::wstring::npos) {
                    before=_wtoi(value.c_str()+4);after=_wtoi(value.c_str()+plus+1);
                    appendGap(context,headers.size(),false);
                    inHunk=true;kind=L'@';headers.push_back(int(lines.size()));
                }
            } else if(!inHunk && (value.starts_with(L"similarity index ") || value.starts_with(L"rename from ") ||
                     value.starts_with(L"rename to ") || value.starts_with(L"copy from ") || value.starts_with(L"copy to "))) {
                // The file header already renders both paths, including non-ASCII names.
                continue;
            } else if(!inHunk && (value.starts_with(L"index ") || value.starts_with(L"--- ") ||
                     value.starts_with(L"+++ ")))continue;
            else if(inHunk && !value.empty() && wcschr(L"+- ",value[0])) {
                kind=value.front();
                if(kind!=L'+')a=before++;
                if(kind!=L'-')b=after++;
                value.erase(0,1);
            }
            if(value.find(L'\t')!=std::wstring::npos) {
                tabbed.emplace_back(lines.size(),std::move(value));
                value=expandTabs(tabbed.back().second);
            }
            maxNumber=std::max({maxNumber,a,b});
            lines.push_back({a,b,kind,std::move(value)});
            lines.back().ending=ending;
        }
        appendGap(context,headers.size(),true);
        indexProjections();
        if(!keys.empty()) {
            std::vector<int> observed;
            for(auto& line:lines) {
                if(line.kind==L'+')line.key=line.newLine;
                if(line.kind==L'-')line.key=-line.oldLine;
                if(line.key)observed.push_back(line.key);
            }
            // Display metadata must never move a selectable line.
            if(keys==Json(observed)) {total=int(observed.size());preview=raw;}
            else for(auto& line:lines)line.key=0;
        }
        if(total)for(int i=0;i<int(lines.size());++i)
            lines[i].group=mygh::patch_text::appendChange(groups,i,lines[i].key);
        if(hunks>0 && int(headers.size())==hunks)preview=raw;
        else headers.clear();
        language=syntax::language(path);
        styleLines();arrangeRows(h,false);
        updateNotice(h);
        if(!independent)set(h,DIFF_CHECKOUT,checkout.is_object()?checkoutSummary()+L"    查看详情":L"");
    }
    #include "diff_notice.inc"
    std::wstring checkoutSummary() const {
        return (checkout.value("safecrlf","")=="true"?std::wstring(L"Git 可能拒绝暂存   "):std::wstring(L"预计下次检出   "))+
            displayCount(checkout.value("count",0))+L" 处 "+wide(checkout.value("from",""))+L" → "+wide(checkout.value("to",""));
    }
    void measure(HWND h) {
        auto dc=GetDC(h);
        auto old=SelectObject(dc,uiFonts(h).mono);
        longest=0;
        int padding=px(h,22);
        int lfWidth=padding+labelWidth(dc,L"LF",uiFonts(h).smallFont);
        int crlfWidth=padding+labelWidth(dc,L"CRLF",uiFonts(h).smallFont);
        int missingWidth=padding+labelWidth(dc,L"末尾无换行",uiFonts(h).smallFont);
        for(const auto& line:lines) {
            if(line.gap>=0 && !shown(line))continue;
            SIZE sz{};
            const auto& value=visibleText(line);
            GetTextExtentPoint32W(dc,value.data(),int(value.size()),&sz);
            if(line.ending==Ending::Missing)sz.cx+=missingWidth;
            else if(line.endingChanged)sz.cx+=line.ending==Ending::CRLF?crlfWidth:lfWidth;
            longest=std::max(longest,int(sz.cx));
        }
        SelectObject(dc,old);ReleaseDC(h,dc);
    }
    void code(HWND h,HDC dc,const Line& line,RECT area,int scroll,bool right) const {
        int saved=SaveDC(dc);
        IntersectClipRect(dc,area.left,area.top,area.right,area.bottom);
        SelectObject(dc,uiFonts(h).mono);SetBkMode(dc,TRANSPARENT);
        int x=int(area.left)-scroll;
        drawEnding(h,dc,line,area,x);
        std::vector<int> advances;
        int row=rowOf[&line-lines.data()];
        bool selected=selectedTextRow(row,right);
        auto tokens=colors(line,right);
        const auto& value=visibleText(line);
        if(selected || line.projection>=0 || !tokens.empty() || line.markCount || (matchSize && line.hitCount)) {
            advances.resize(value.size());
            SIZE sz{};
            if(!GetTextExtentExPointW(dc,value.data(),int(value.size()),INT_MAX,nullptr,advances.data(),&sz))
                advances.clear();
            else if(line.projection>=0) {
                const auto& columns=projections[line.projection].text.columns;
                // Control labels expand the line while joined emoji shorten
                // it. Map from an immutable measurement in either direction.
                auto measured=std::move(advances);
                advances.resize(line.value.size());
                for(size_t i=1;i<columns.size();++i)advances[i-1]=columns[i]?measured[columns[i]-1]:0;
            }
        }
        if(!advances.empty()) {
            for(int i=line.firstMark;i<line.firstMark+line.markCount;++i) {
                auto range=marks[i];
                int left=x+(range.start?advances[range.start-1]:0);
                int end=x+advances[rangeEnd(line,range.end)-1];
                fill(dc,{left,area.top,end,area.bottom},line.kind==L'+'?
                    (dark?RGB(30,97,60):RGB(172,238,187)):(dark?RGB(128,43,48):RGB(255,192,189)));
            }
            for(int i=line.firstHit;matchSize && i<line.firstHit+line.hitCount;++i) {
                int start=hits[i].offset;
                int left=x+(start?advances[start-1]:0),end=x+advances[rangeEnd(line,start+matchSize)-1];
                if(left>=area.right)break;
                if(end>area.left)fill(dc,{left,area.top,end,area.bottom},
                    dark?RGB(104,84,11):RGB(255,244,153));
            }
        }
        // Measure once across the entire line. A color boundary never changes
        // the x coordinate of subsequent text, search hits or inline edits.
        int pos=0;
        auto drawRun=[&](int end,COLORREF tone) {
            if(end<=pos)return;
            area.left=x+(pos?advances[pos-1]:0);
            if(area.left<area.right) {
                SetTextColor(dc,tone);
                int begin=visibleColumn(line,pos);
                DrawTextW(dc,value.data()+begin,visibleColumn(line,end)-begin,&area,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
            }
            pos=end;
        };
        if(!advances.empty()) {
            int hit=line.firstHit,limit=hit+(matchSize?line.hitCount:0);
            for(const auto& span:tokens) {
                drawRun(span.start,ink);
                while(hit<limit && hits[hit].offset+matchSize<=span.start)++hit;
                bool matched=hit<limit && hits[hit].offset<span.end;
                drawRun(span.end,matched?ink:syntax::color(span.tone));
            }
        }
        drawRun(int(line.value.size()),line.kind==L'@'?accent:ink);
        // A shared context line has one result, even when painted twice.
        // Keep syntax colors outside the match and let an actual text
        // selection take precedence while the user starts a new search.
        if(matchSize && !advances.empty() && !hasTextSelection() &&
           currentHit>=line.firstHit && currentHit<line.firstHit+line.hitCount &&
           (!split() || line.kind!=L' ' || right==rightSide)) {
            int from=hits[currentHit].offset;
            int left=x+(from?advances[from-1]:0),end=x+advances[rangeEnd(line,from+matchSize)-1];
            int state=SaveDC(dc);
            if(IntersectClipRect(dc,left,area.top,end,area.bottom)!=NULLREGION) {
                fill(dc,{left,area.top,end,area.bottom},GetSysColor(COLOR_HIGHLIGHT));
                SetTextColor(dc,GetSysColor(COLOR_HIGHLIGHTTEXT));
                area.left=x;
                DrawTextW(dc,value.data(),int(value.size()),&area,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
            }
            RestoreDC(dc,state);
        }
        if(line.projection>=0 && !advances.empty())drawDirections(h,dc,line,x,area,advances);
        if(selected && (!advances.empty() || line.value.empty())) {
            auto [from,to]=textRange(row,int(line.value.size()));
            int left=x+(from?advances[from-1]:0),end=x+(to?advances[to-1]:0);
            if(row<std::max(textStart.row,textEnd.row))end+=4;
            if(left<end) {
                int state=SaveDC(dc);
                fill(dc,{left,area.top,end,area.bottom},RGB(9,105,218));
                IntersectClipRect(dc,left,area.top,end,area.bottom);
                SetTextColor(dc,white);area.left=x;
                DrawTextW(dc,value.data(),int(value.size()),&area,DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
                RestoreDC(dc,state);
            }
        }
        if(line.projection>=0 && !advances.empty())drawEmoji(h,dc,line,x,area,advances);
        RestoreDC(dc,saved);
    }
    void cell(HWND h,HDC dc,int index,RECT r,bool right,int scroll) const {
        if(index<0){fill(dc,r,canvas);return;}
        const auto& line=lines[index];
        auto x=[&](int n){return int(r.left)+groupWidth(h,right)+px(h,n);};
        bool plus=line.kind==L'+',minus=line.kind==L'-',hunk=line.kind==L'@';
        auto bg=plus?(dark?RGB(19,55,35):RGB(218,251,225)):minus?(dark?RGB(72,27,35):RGB(255,235,233)):
            hunk?highlight:surface;
        fill(dc,r,bg);
        int edge=r.left+gutter(h,right);
        bool included=line.key && (lineDrag.contains(index)?lineDrag.adding:line.included);
        if(plus || minus) {
            auto shade=plus?(dark?RGB(26,71,47):RGB(186,242,201)):(dark?RGB(93,37,46):RGB(255,213,209));
            fill(dc,{r.left,r.top,edge,r.bottom},included?blue:shade);
            if(included && preferences.showDiffCheckMarks) {
                int mid=(r.top+r.bottom)/2;
                Gdiplus::Graphics g(dc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                Gdiplus::Pen mark(rgb(white),1.7f);
                g.DrawLine(&mark,x(6),mid,x(10),mid+px(h,4));
                g.DrawLine(&mark,x(10),mid+px(h,4),x(17),mid-px(h,4));
            } else if(line.key && preferences.showDiffCheckMarks)fill(dc,{x(9),r.top+px(h,7),x(14),r.top+px(h,12)},muted);
            label(dc,{edge+1,r.top,edge+codePadding(h),r.bottom},plus?L"+":L"−",uiFonts(h).mono,ink,DT_CENTER);
        }
        if(hunk && total)label(dc,{r.left+px(h,2),r.top,edge,r.bottom},edge-r.left<px(h,58)?L"整块":L"选择整块",uiFonts(h).compactFont,accent,DT_CENTER);
        auto number=[&](int n,int offset) {
            if(n)label(dc,{std::max(int(r.left),edge-px(h,offset+42)),r.top,edge-px(h,offset),r.bottom},std::to_wstring(n),uiFonts(h).mono,included?white:muted,DT_RIGHT);
        };
        if(split())number(right?line.newLine:line.oldLine,5);
        else {number(line.oldLine,51);number(line.newLine,6);}
        fill(dc,{edge,r.top,edge+1,r.bottom},border());
        code(h,dc,line,{edge+(hunk?px(h,9):codePadding(h)),r.top,r.right,r.bottom},((hunk || !line.kind) && line.projection<0)?0:scroll,right);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& item) const {
        if(item.itemID>=display.size())return;
        auto row=display[item.itemID];
        auto r=item.rcItem;
        auto dc=item.hDC;
        int scroll=GetScrollPos(item.hwndItem,SB_HORZ);
        // The owner-draw listbox offsets the DC by -scroll before WM_DRAWITEM.
        // Anchor both gutters in client coordinates. Only code() scrolls text.
        int client=width(h);
        r.left=scroll;r.right=scroll+client;
        int mid=scroll+client/2;
        if(row.left>=0 && lines[row.left].kind==L'~') {
            drawGap(h,item,r,gaps[lines[row.left].gap]);return;
        }
        bool pair=split() && (row.left!=row.right || lines[row.left].kind==L' ');
        if(pair) {
            cell(h,dc,row.left,{r.left,r.top,mid,r.bottom},false,scroll);
            cell(h,dc,row.right,{mid,r.top,r.right,r.bottom},true,scroll);
            fill(dc,{mid,r.top,mid+1,r.bottom},border());
            if(rightSide || row.left<0) {
                if(row.right>=0)r.left=mid;
                else r.right=mid;
            } else r.right=mid;
        } else cell(h,dc,row.left,r,false,scroll);
        if(total)drawGroup(h,dc,item,split()?mid:scroll);
        drawReviewFrame(h,dc,int(item.itemID),scroll,client,r.top,r.bottom);
        if(!headers.empty() && (item.itemState&ODS_SELECTED))fill(dc,{r.left,r.top,r.left+px(h,3),r.bottom},blue);
        if(item.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    }
} patchView;
bool mainReviewOpen(){return patchView.reviewing;}
bool mainHasDiffContext(){return !patchView.gaps.empty();}
int mainDiffNoticeHeight(HWND h){return patchView.warningHeight(h);}
bool hasCheckoutNotice(){return patchView.checkout.is_object();}
