// A display row refers to original patch lines. Never regenerate a patch
// from the aligned columns: the Git index uses the original signed keys.
struct DisplayRow {int left,right;};
std::vector<DisplayRow> display;
std::vector<int> rowOf;
bool rightSide=false;
int logical(int row,bool right,bool fallback=false) const {
    if(size_t(row)>=display.size())return -1;
    const auto& pair=display[row];
    int id=right?pair.right:pair.left;
    return id>=0 || !fallback?id:right?pair.left:pair.right;
}
std::vector<mygh::inline_diff::Range> marks;
void alignRows() {
    display.clear();rowOf.resize(lines.size());marks.clear();
    review.edits.clear();tabRows.clear();
    changedEndings=0;
    mygh::inline_diff::Matcher matcher;
    auto record=[&](Line& line,const auto& ranges) {
        line.firstMark=int(marks.size());line.markCount=int(ranges.size());
        marks.insert(marks.end(),ranges.begin(),ranges.end());
    };
    auto add=[&](int left,int right) {
        if(left>=0)rowOf[left]=int(display.size());
        if(right>=0)rowOf[right]=int(display.size());
        display.push_back({left,right});
    };
    int n=int(lines.size());
    for(int i=0;i<n;) {
        if(lines[i].kind==L'~') {
            auto& gap=gaps[lines[i].gap];
            for(int j=1;j<=gap.down;++j)add(i+j,i+j);
            if(gap.hidden()){tabRows.push_back(int(display.size()));add(i,i);}
            else rowOf[i]=int(display.size())-(gap.down?1:0);
            for(int j=gap.down+1;j<=gap.count-gap.up;++j)rowOf[i+j]=rowOf[i];
            for(int j=gap.count-gap.up+1;j<=gap.count;++j)add(i+j,i+j);
            i+=gap.count+1;continue;
        }
        if(lines[i].kind!=L'-' && lines[i].kind!=L'+') {
            add(i,i);++i;continue;
        }
        int old=i;
        while(i<n && lines[i].kind==L'-')++i;
        int updated=i;
        while(i<n && lines[i].kind==L'+')++i;
        review.edits.push_back({old,updated,i});
        if(lines[old].group>=0)tabRows.push_back(int(display.size()));
        for(int j=0;j<std::min(updated-old,i-updated);++j) {
            auto& before=lines[old+j];
            auto& after=lines[updated+j];
            before.endingChanged=after.endingChanged=mygh::patch_text::changed(before.ending,after.ending);
            if(before.endingChanged)++changedEndings;
            matcher.compare(before.value,after.value);
            record(before,matcher.removed);record(after,matcher.added);
        }
        if(!split()) {
            for(int j=old;j<i;++j)add(j,j);
            continue;
        }
        for(int j=0;j<std::max(updated-old,i-updated);++j)
            add(old+j<updated?old+j:-1,updated+j<i?updated+j:-1);
    }
}
bool compactColumns(HWND h) const {return split() && width(h)<px(h,480);}
int groupWidth(HWND h,bool right) const {
    return total && (!split() || right)?px(h,preferences.showDiffCheckMarks?22:14):0;
}
int gutter(HWND h,bool right=false) const {
    int base=!split()?91:compactColumns(h) && maxNumber<=9999?37:47;
    return px(h,base+(total && preferences.showDiffCheckMarks?20:0))+groupWidth(h,right);
}
int codePadding(HWND h) const {return px(h,compactColumns(h)?17:25);}
int width(HWND h) const {
    RECT rect{};GetClientRect(GetDlgItem(h,PATCH_VIEW),&rect);
    return int(rect.right);
}
int longest=0,maxNumber=0;
void extent(HWND h) const {
    int extra=split()?width(h)/2:0;
    send(h,PATCH_VIEW,LB_SETHORIZONTALEXTENT,lines.empty()?0:extra+gutter(h,true)+codePadding(h)+px(h,4)+longest);
}
std::vector<Hit> hits;
Hit firstHidden{-1,-1};
int hiddenHits=0;
std::wstring foldCaption() const {
    if(beforeFull)return L"恢复视图";
    if(!folded())return L"收起全部";
    if(!hiddenHits)return L"展开全文";
    return L"展开 "+(hiddenHits>=1000?std::wstring(L"999+"):std::to_wstring(hiddenHits))+L" 处";
}
int currentHit=-1,matchSize=0;
void revealOffset(HWND h,Hit hit,int length) {
    int row=rowOf[hit.line];
    side(split() && (display[row].left!=hit.line || (rightSide && display[row].right==hit.line)));
    auto list=GetDlgItem(h,PATCH_VIEW);
    send(h,PATCH_VIEW,LB_SETCURSEL,row);
    RECT area{};GetClientRect(list,&area);
    int count=std::max(1,int(area.bottom)/std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT))));
    int top=int(send(h,PATCH_VIEW,LB_GETTOPINDEX));
    if(row<=top || row>=top+count-1)send(h,PATCH_VIEW,LB_SETTOPINDEX,std::max(0,row-count/3));
    HDC dc=GetDC(list);
    auto old=SelectObject(dc,uiFonts(h).mono);
    SIZE left{},end{};
    const auto& line=lines[hit.line];
    auto value=visibleText(line).data();
    GetTextExtentPoint32W(dc,value,visibleColumn(line,hit.offset),&left);
    GetTextExtentPoint32W(dc,value,visibleColumn(line,rangeEnd(line,hit.offset+length)),&end);
    SelectObject(dc,old);ReleaseDC(list,dc);
    int visible=std::max(1,width(h)/(split()?2:1)-gutter(h,rightSide)-codePadding(h)-px(h,2));
    int scroll=GetScrollPos(list,SB_HORZ);
    if(left.cx<scroll || end.cx>scroll+visible) {
        // Leave a margin only if it will not push the match off the right edge.
        int spare=std::max(0,visible-int(end.cx-left.cx));
        int dest=std::clamp(int(left.cx)-std::min(visible/4,spare/2),0,65535);
        send(h,PATCH_VIEW,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,dest));
    }
}
void locate(HWND h,int step=0) {
    if(!hits.empty()) {
        resetText(GetDlgItem(h,PATCH_VIEW));
        int n=int(hits.size());
        currentHit=(currentHit+step+n)%n;
        auto hit=hits[currentHit];
        revealOffset(h,hit,matchSize);
    }
    set(h,DIFF_COUNT,!matchSize || transition.deadline?L"":hits.empty()?(hiddenHits?L"可见 0":L"无匹配"):std::to_wstring(currentHit+1)+L" / "+std::to_wstring(hits.size()));
    enabled(h,DIFF_CLEAR,matchSize!=0);
    enabled(h,DIFF_PREV,!hits.empty());enabled(h,DIFF_NEXT,!hits.empty());
    InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
}
void search(HWND h,int keep=-1,int offset=-1) {
    hits.clear();currentHit=-1;hiddenHits=0;firstHidden={-1,-1};
    auto term=finding()?text(h,DIFF_QUERY):std::wstring();
    matchSize=int(term.size());
    if(matchSize) {
        auto visit=[&](int index,bool hidden=false) {
            if(index<0 || lines[index].kind==L'@' || lines[index].kind==L'~' || !lines[index].kind)return;
            auto& line=lines[index];
            const auto& value=line.value;
            line.firstHit=int(hits.size());line.hitCount=0;
            for(int start=0;start+matchSize<=int(value.size());) {
                int pos=FindStringOrdinal(FIND_FROMSTART,value.c_str()+start,int(value.size())-start,
                    term.c_str(),matchSize,TRUE);
                if(pos<0)break;
                start+=pos;
                // Prefer the selected occurrence over an earlier overlapping
                // match, e.g. selecting the last "ana" in "banana".
                if(index==keep && start<offset && offset<start+matchSize &&
                   offset+matchSize<=int(value.size()) &&
                   CompareStringOrdinal(value.data()+offset,matchSize,term.data(),matchSize,TRUE)==CSTR_EQUAL)
                    start=offset;
                if(hidden) {
                    if(!hiddenHits)firstHidden={index,start};
                    if(++hiddenHits>=1000)return;
                } else {
                    if(index==keep && start==offset)currentHit=int(hits.size());
                    hits.push_back({index,start});++line.hitCount;
                }
                start+=matchSize;
            }
        };
        for(auto row:display) {
            visit(row.left);
            if(row.right!=row.left)visit(row.right);
        }
        // Count each folded source line once. Hidden matches never become
        // selectable or enter the navigation list until the user expands it.
        for(auto& gap:gaps) {
            if(hiddenHits>=1000)break;
            for(int n=gap.down+1;n<=gap.count-gap.up && hiddenHits<1000;++n)visit(gap.marker+n,true);
        }
    }
    if(gaps.empty())ShowWindow(GetDlgItem(h,DIFF_CONTEXT),SW_HIDE);
    else if(finding()) {
        set(h,DIFF_CONTEXT,foldCaption());
        InvalidateRect(GetDlgItem(h,DIFF_CONTEXT),nullptr,FALSE);
    }
    if(!hits.empty() && currentHit<0)currentHit=0;
    locate(h);
}
bool settingQuery=false;
template<class Layout>
bool searchCommand(HWND h,int id,int notification,Layout layout) {
    if(id>=DIFF_REVIEW && id<=REVIEW_CLOSE) {
        if(notification==BN_CLICKED)reviewCommand(h,id,layout);
    } else if(id==DIFF_FIND || id==DIFF_CLOSE) {
        bool opening=id==DIFF_FIND;
        bool changed=finding()!=opening;
        Hit anchorHit{-1,-1};
        if(opening)if(auto selection=selectedQuery()) {
            anchorHit=selection->hit;
            // WM_SETTEXT sends EN_CHANGE synchronously. Search once after
            // layout, without first scrolling to the start of the file.
            settingQuery=true;
            set(h,DIFF_QUERY,std::wstring(selection->term));
            settingQuery=false;
        }
        if(changed) {
            finding()=opening;
            layout();
        }
        if(changed || anchorHit.line>=0)search(h,anchorHit.line,anchorHit.offset);
        SetFocus(GetDlgItem(h,opening?DIFF_QUERY:PATCH_VIEW));
        if(opening)send(h,DIFF_QUERY,EM_SETSEL,0,-1);
    } else if(id==DIFF_QUERY) {
        if(notification==EN_CHANGE && finding() && !settingQuery)search(h);
    } else if(id==DIFF_CONTEXT && finding()) {
        if(notification==BN_CLICKED && !gaps.empty() && IsWindowVisible(GetDlgItem(h,id))) {
            changeContext(h,folded()?Expansion::All:Expansion::Collapse,-1,true);
            SetFocus(GetDlgItem(h,DIFF_QUERY));
        }
    } else if(id==DIFF_CLEAR && finding()) {
        SetFocus(GetDlgItem(h,DIFF_QUERY));
        set(h,DIFF_QUERY,L"");
    } else if((id==DIFF_PREV || id==DIFF_NEXT) && finding()) {
        locate(h,id==DIFF_PREV?-1:1);
    } else return false;
    return true;
}
void arrangeRows(HWND h,bool preserve,std::optional<Hit> target=std::nullopt) {
    resetText(GetDlgItem(h,PATCH_VIEW));
    endLineDrag(GetDlgItem(h,PATCH_VIEW));
    auto caret=preserve?logical(int(send(h,PATCH_VIEW,LB_GETCURSEL)),rightSide,true):-1;
    auto top=preserve?logical(int(send(h,PATCH_VIEW,LB_GETTOPINDEX)),false,true):-1;
    auto hit=target.value_or(preserve && currentHit>=0?hits[currentHit]:Hit{-1,-1});
    hotGroup=-1;alignRows();measure(h);
    rightSide=caret>=0 && display[rowOf[caret]].left!=caret;
    anchor=-1;
    send(h,PATCH_VIEW,LB_SETCOUNT,display.size());
    int first=headers.empty()?(total?0:-1):headers.front();
    send(h,PATCH_VIEW,LB_SETCURSEL,caret>=0?rowOf[caret]:first<0?-1:rowOf[first]);
    extent(h);
    if(!preserve)send(h,PATCH_VIEW,WM_HSCROLL,SB_LEFT);
    send(h,PATCH_VIEW,LB_SETTOPINDEX,top<0?0:rowOf[top]);
    search(h,hit.line,hit.offset);
    if(reviewing && preserve && !target && caret>=0 && review.find(caret)>=0 && !hits.empty()) {
        side(split() && display[rowOf[caret]].left!=caret);
        send(h,PATCH_VIEW,LB_SETCURSEL,rowOf[caret]);
        if(top>=0)send(h,PATCH_VIEW,LB_SETTOPINDEX,rowOf[top]);
    }
}
