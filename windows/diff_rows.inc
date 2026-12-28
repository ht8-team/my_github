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
// Refine the color within a replacement, leaving shared text unmarked.
// Keep surrogate pairs intact even when two emoji share a high surrogate.
static void markReplacement(Line& old,Line& updated) {
    const auto& a=old.value;
    const auto& b=updated.value;
    size_t first=0,last=0,shorter=std::min(a.size(),b.size());
    while(first<shorter && a[first]==b[first])++first;
    if(first && IS_HIGH_SURROGATE(a[first-1]))--first;
    while(last<shorter-first && a[a.size()-1-last]==b[b.size()-1-last])++last;
    if(last && IS_LOW_SURROGATE(a[a.size()-last]))--last;
    if(!first && !last)return;
    old.markStart=updated.markStart=int(first);
    old.markEnd=int(a.size()-last);updated.markEnd=int(b.size()-last);
}
void alignRows() {
    display.clear();rowOf.resize(lines.size());
    auto add=[&](int left,int right) {
        if(left>=0)rowOf[left]=int(display.size());
        if(right>=0)rowOf[right]=int(display.size());
        display.push_back({left,right});
    };
    int n=int(lines.size());
    for(int i=0;i<n;) {
        if(lines[i].kind!=L'-' && lines[i].kind!=L'+') {
            add(i,i);++i;continue;
        }
        int old=i;
        while(i<n && lines[i].kind==L'-')++i;
        int updated=i;
        while(i<n && lines[i].kind==L'+')++i;
        for(int j=0;j<std::min(updated-old,i-updated);++j)
            markReplacement(lines[old+j],lines[updated+j]);
        if(!localView.splitDiff) {
            for(int j=old;j<i;++j)add(j,j);
            continue;
        }
        for(int j=0;j<std::max(updated-old,i-updated);++j)
            add(old+j<updated?old+j:-1,updated+j<i?updated+j:-1);
    }
}
bool compactColumns(HWND h) const {return localView.splitDiff && width(h)<px(h,480);}
int gutter(HWND h) const {
    int base=!localView.splitDiff?91:compactColumns(h) && maxNumber<=9999?37:47;
    return px(h,base+(total?20:0));
}
int codePadding(HWND h) const {return px(h,compactColumns(h)?17:25);}
int width(HWND h) const {
    RECT rect{};GetClientRect(GetDlgItem(h,PATCH_VIEW),&rect);
    return int(rect.right);
}
int longest=0,maxNumber=0;
void extent(HWND h) const {
    int extra=localView.splitDiff?width(h)/2:0;
    send(h,PATCH_VIEW,LB_SETHORIZONTALEXTENT,lines.empty()?0:extra+gutter(h)+codePadding(h)+px(h,4)+longest);
}
struct Hit {int line,offset;};
std::vector<Hit> hits;
int currentHit=-1,matchSize=0;
void locate(HWND h,int step=0) {
    if(!hits.empty()) {
        int n=int(hits.size());
        currentHit=(currentHit+step+n)%n;
        auto hit=hits[currentHit];
        int row=rowOf[hit.line];
        side(localView.splitDiff && display[row].left!=hit.line);
        auto list=GetDlgItem(h,PATCH_VIEW);
        send(h,PATCH_VIEW,LB_SETCURSEL,row);
        RECT area{};GetClientRect(list,&area);
        int count=std::max(1,int(area.bottom)/std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT))));
        int top=int(send(h,PATCH_VIEW,LB_GETTOPINDEX));
        if(row<=top || row>=top+count-1)send(h,PATCH_VIEW,LB_SETTOPINDEX,std::max(0,row-count/3));
        HDC dc=GetDC(list);
        auto old=SelectObject(dc,mono);
        SIZE left{},end{};
        auto value=lines[hit.line].value.c_str();
        GetTextExtentPoint32W(dc,value,hit.offset,&left);
        GetTextExtentPoint32W(dc,value,hit.offset+matchSize,&end);
        SelectObject(dc,old);ReleaseDC(list,dc);
        int visible=std::max(1,width(h)/(localView.splitDiff?2:1)-gutter(h)-codePadding(h)-px(h,2));
        int scroll=GetScrollPos(list,SB_HORZ);
        if(left.cx<scroll || end.cx>scroll+visible) {
            // Leave a margin only if it will not push the match off the right edge.
            int spare=std::max(0,visible-int(end.cx-left.cx));
            int dest=std::clamp(int(left.cx)-std::min(visible/4,spare/2),0,65535);
            send(h,PATCH_VIEW,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,dest));
        }
    }
    set(h,DIFF_COUNT,matchSize?std::to_wstring(currentHit+1)+L" / "+std::to_wstring(hits.size()):L"");
    enabled(h,DIFF_PREV,!hits.empty());enabled(h,DIFF_NEXT,!hits.empty());
    InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
}
void search(HWND h,int keep=-1,int offset=-1) {
    hits.clear();currentHit=-1;
    auto term=localView.findDiff?text(h,DIFF_QUERY):std::wstring();
    matchSize=int(term.size());
    if(matchSize)for(auto row:display) {
        auto visit=[&](int index) {
            if(index<0 || lines[index].kind==L'@' || !lines[index].kind)return;
            auto& line=lines[index];
            const auto& value=line.value;
            line.firstHit=int(hits.size());line.hitCount=0;
            for(int start=0;start+matchSize<=int(value.size());) {
                int pos=FindStringOrdinal(FIND_FROMSTART,value.c_str()+start,int(value.size())-start,
                    term.c_str(),matchSize,TRUE);
                if(pos<0)break;
                start+=pos;
                if(index==keep && start==offset)currentHit=int(hits.size());
                hits.push_back({index,start});++line.hitCount;
                start+=matchSize;
            }
        };
        visit(row.left);
        if(row.right!=row.left)visit(row.right);
    }
    if(!hits.empty() && currentHit<0)currentHit=0;
    locate(h);
}
void arrangeRows(HWND h,bool preserve) {
    auto caret=preserve?logical(int(send(h,PATCH_VIEW,LB_GETCURSEL)),rightSide,true):-1;
    auto top=preserve?logical(int(send(h,PATCH_VIEW,LB_GETTOPINDEX)),false,true):-1;
    auto hit=preserve && currentHit>=0?hits[currentHit]:Hit{-1,-1};
    alignRows();
    rightSide=caret>=0 && display[rowOf[caret]].left!=caret;
    anchor=dragStart=dragEnd=-1;
    send(h,PATCH_VIEW,LB_SETCOUNT,display.size());
    int first=headers.empty()?(total?0:-1):headers.front();
    send(h,PATCH_VIEW,LB_SETCURSEL,caret>=0?rowOf[caret]:first<0?-1:rowOf[first]);
    extent(h);
    if(!preserve)send(h,PATCH_VIEW,WM_HSCROLL,SB_LEFT);
    send(h,PATCH_VIEW,LB_SETTOPINDEX,top<0?0:rowOf[top]);
    search(h,hit.line,hit.offset);
}
