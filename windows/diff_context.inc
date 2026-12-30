// Extra lines have no Git selection keys. Keep one permanent marker per gap
// and map only the revealed parts into the virtual list. A hunk header still
// denotes exactly one original patch hunk, even after the entire file opens.
struct Gap {
    int marker,count;
    bool first,last;
    int down=0,up=0;
    int hidden() const {return count-down-up;}
    bool both() const {return !first && !last && hidden()>20;}
};
std::vector<Gap> gaps;
// Remember only fold extents and logical positions. The patch, line choices,
// syntax and clipboard selection do not belong to the temporary full view.
struct Hit {int line,offset;};
struct FoldView {
    std::vector<Gap> original;
    int top=-1,caret=-1,scroll=0;
    bool right=false;
    Hit hit{-1,-1};
    std::wstring query;
};
std::optional<FoldView> beforeFull;
bool folded() const {
    return std::any_of(gaps.begin(),gaps.end(),[](const Gap& gap){return gap.hidden()>0;});
}
unsigned long long revision=0;
void appendGap(const mygh::DiffContext& context,size_t ordinal,bool tail) {
    size_t id=gaps.size();
    if(id>=context.size() || context[id].beforeHunk!=ordinal)return;
    const auto& source=context[id];
    if(source.lines.empty())return;
    gaps.push_back({int(lines.size()),int(source.lines.size()),ordinal==0,tail});
    lines.push_back({0,0,L'~',{}});
    lines.back().gap=int(id);
    int offset=0;
    for(const auto& raw:source.lines) {
        auto value=wide(raw);
        if(value.find(L'\t')!=value.npos) {
            tabbed.emplace_back(lines.size(),std::move(value));
            value=expandTabs(tabbed.back().second);
        }
        int a=source.oldStart+offset,b=source.newStart+offset;
        maxNumber=std::max({maxNumber,a,b});
        lines.push_back({a,b,L' ',std::move(value)});
        lines.back().gap=int(id);
        ++offset;
        if(source.missingFinalLF && offset==int(source.lines.size()))lines.back().ending=Ending::Missing;
    }
}
bool shown(const Line& line) const {
    const auto& gap=gaps[line.gap];
    int pos=int(&line-lines.data())-gap.marker;
    return pos>0 && (pos<=gap.down || pos>gap.count-gap.up);
}
int gapAt(int row) const {
    int i=logical(row,false);
    return i>=0 && lines[i].kind==L'~'?lines[i].gap:-1;
}
void drawGap(HWND h,const DRAWITEMSTRUCT& item,RECT r,const Gap& gap) const {
    auto u=[&](int n){return px(h,n);};
    auto dc=item.hDC;
    fill(dc,r,canvas);
    fill(dc,{r.left,r.top,r.right,r.top+1},border());
    fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
    auto count=std::to_wstring(gap.hidden());
    auto action=[&](int x,bool up,const std::wstring& value) {
        int mid=(r.top+r.bottom)/2;
        glyph(dc,up?DIFF_PREV:DIFF_NEXT,x,mid-u(8),u(16),accent);
        label(dc,{x+u(20),r.top,r.right-u(4),r.bottom},value,uiFonts(h).compactFont,accent);
    };
    if(gap.both()) {
        action(r.left+u(8),false,L"向下展开 20 行");
        action(r.right-u(116),true,L"向上展开 20 行");
        label(dc,{r.left+u(112),r.top,r.right-u(118),r.bottom},L"已折叠 "+count+L" 行",uiFonts(h).compactFont,muted,DT_CENTER);
    } else {
        bool up=gap.first;
        auto caption=gap.hidden()<=20?L"展开 "+count+L" 行":std::wstring(up?L"向上展开 20 行":L"向下展开 20 行");
        action(r.left+u(8),up,caption);
        if(gap.hidden()>20)label(dc,{r.left+u(120),r.top,r.right-u(12),r.bottom},
            L"已折叠 "+count+L" 行",uiFonts(h).compactFont,muted,DT_RIGHT);
    }
    if(item.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
}
enum class Expansion {Down,Up,All,Collapse};
void changeContext(HWND h,Expansion action,int gapId=-1,bool fromSearch=false) {
    if(gaps.empty() || lineDrag.active() || textDrag || transition.deadline)return;
    auto item=GetDlgItem(h,PATCH_VIEW);
    int previousTop=int(send(h,PATCH_VIEW,LB_GETTOPINDEX));
    std::optional<FoldView> restore;
    std::optional<Hit> target;
    if(action==Expansion::All) {
        if(!folded())return;
        beforeFull=FoldView{gaps,logical(previousTop,false,true),
            logical(int(send(h,PATCH_VIEW,LB_GETCURSEL)),rightSide,true),GetScrollPos(item,SB_HORZ),rightSide};
        if(currentHit>=0) {
            beforeFull->hit=hits[currentHit];
            beforeFull->query=text(h,DIFF_QUERY);
        }
        if(fromSearch && firstHidden.line>=0)target=firstHidden;
        for(auto& gap:gaps){gap.down=gap.count;gap.up=0;}
    } else if(action==Expansion::Collapse) {
        if(beforeFull) {
            restore=std::exchange(beforeFull,std::nullopt);
            gaps=std::move(restore->original);
            if(restore->hit.line>=0 && finding() && text(h,DIFF_QUERY)==restore->query)target=restore->hit;
        } else for(auto& gap:gaps)gap.down=gap.up=0;
    } else {
        if(size_t(gapId)>=gaps.size())return;
        auto& gap=gaps[gapId];
        if(!gap.hidden())return;
        int step=std::min(gap.hidden(),20);
        if(gap.first || (!gap.last && action==Expansion::Up))gap.up+=step;else gap.down+=step;
        send(h,PATCH_VIEW,LB_SETCURSEL,rowOf[gap.marker]);
    }
    arrangeRows(h,true,target);
    if(restore) {
        // Re-map after any intervening change between unified and split.
        if(restore->caret>=0) {
            int row=rowOf.at(restore->caret);
            side(split() && (display[row].left!=restore->caret ||
                 (restore->right && display[row].right==restore->caret)));
            send(h,PATCH_VIEW,LB_SETCURSEL,row);
        } else send(h,PATCH_VIEW,LB_SETCURSEL,-1);
        if(restore->top>=0)send(h,PATCH_VIEW,LB_SETTOPINDEX,rowOf.at(restore->top));
        send(h,PATCH_VIEW,WM_HSCROLL,MAKEWPARAM(SB_THUMBPOSITION,std::clamp(restore->scroll,0,65535)));
    } else if(gapId>=0) {
        auto& gap=gaps[gapId];
        int row=rowOf[gap.marker];
        RECT area{};GetClientRect(item,&area);
        int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
        int visible=std::max(2,int(area.bottom)/height);
        // Keep the next expansion control in view without jumping back to a
        // search hit elsewhere in the file.
        send(h,PATCH_VIEW,LB_SETCURSEL,row);
        send(h,PATCH_VIEW,LB_SETTOPINDEX,std::clamp(previousTop,std::max(0,row-visible+2),row));
    }
    InvalidateRect(item,nullptr,FALSE);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(PATCH_VIEW,LBN_SELCHANGE),LPARAM(item));
}
#include "diff_menu.inc"
bool contextInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    if(textInput(h,item,msg,w,l))return true;
    if(lineDrag.active() || !IsWindowVisible(item))return false;
    if(msg==WM_CONTEXTMENU)return showPatchMenu(h,item,l);
    if(!independent && total && (msg==WM_KEYDOWN || msg==WM_GETDLGCODE) && w==VK_RETURN &&
       GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0) {
        int id=groupAt(int(send(h,PATCH_VIEW,LB_GETCURSEL)));
        if(id>=0) {
            if(msg==WM_KEYDOWN && !(l&(1L<<30)))togglePatchGroup(h,id);
            return true;
        }
    }
    if((msg==WM_KEYDOWN || msg==WM_GETDLGCODE) && w==VK_DELETE && GetKeyState(VK_CONTROL)>=0 &&
       GetKeyState(VK_MENU)>=0) {
        if(GetKeyState(VK_SHIFT)<0) {
            int group=groupAt(int(send(h,PATCH_VIEW,LB_GETCURSEL)));
            if(independent || group<0 || !canDiscardLines())return false;
            if(msg==WM_KEYDOWN && !(l&(1L<<30)))discardPatchLines(h,groupKeys(group));
            return true;
        }
        auto target=discardTarget(int(send(h,PATCH_VIEW,LB_GETCURSEL)),rightSide,true);
        if(target.empty())return false;
        if(msg==WM_KEYDOWN && !(l&(1L<<30))) {
            if(target.line)discardPatchLines(h,{target.line});
            else discardPatchLines(h,target.block);
        }
        return true;
    }
    if(gaps.empty())return false;
    if(msg==WM_KEYDOWN || msg==WM_GETDLGCODE) {
        if(GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_MENU)<0)return false;
        if(w!=VK_RETURN && w!=VK_ADD && w!=VK_SUBTRACT)return false;
        int gap=gapAt(int(send(h,PATCH_VIEW,LB_GETCURSEL)));
        if(w==VK_RETURN && gap<0)return false;
        if(msg==WM_KEYDOWN && !(l&(1L<<30))) {
            if(w==VK_RETURN) {
                changeContext(h,GetKeyState(VK_SHIFT)<0?Expansion::Up:Expansion::Down,gap);
                // Preserve keyboard access when the expansion control disappears.
                // Prefer the next fold in document order, then the preceding one.
                if(!gaps[gap].hidden()) {
                    int next=gap+1;
                    while(next<int(gaps.size()) && !gaps[next].hidden())++next;
                    if(next==int(gaps.size())) {
                        next=gap-1;
                        while(next>=0 && !gaps[next].hidden())--next;
                    }
                    if(next>=0)focusDiffRow(h,rowOf[gaps[next].marker]);
                }
            }
            else changeContext(h,w==VK_ADD?Expansion::All:Expansion::Collapse);
        }
        return true;
    }
    if(msg!=WM_SETCURSOR && msg!=WM_LBUTTONDOWN && msg!=WM_LBUTTONDBLCLK)return false;
    POINT p{short(LOWORD(l)),short(HIWORD(l))};
    if(msg==WM_SETCURSOR){GetCursorPos(&p);ScreenToClient(item,&p);}
    RECT client{};GetClientRect(item,&client);
    if(!PtInRect(&client,p))return false;
    int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
    int gap=gapAt(int(send(h,PATCH_VIEW,LB_GETTOPINDEX))+p.y/height);
    if(gap<0)return false;
    if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_HAND));return true;}
    SetFocus(item);
    changeContext(h,gaps[gap].both() && p.x>=client.right/2?Expansion::Up:Expansion::Down,gap);
    return true;
}
