// Navigation uses the rendered patch, including read-only previews. The
// editable group table is deliberately reserved for changes with Git keys.
mygh::patch_text::EditIndex review;
std::vector<int> tabRows;
bool reviewing=false;
int activeEdit=-1;

int caretLine(HWND h) const {
    return logical(int(send(h,PATCH_VIEW,LB_GETCURSEL)),rightSide,true);
}
void updateReview(HWND h) {
    if(!reviewing)return;
    int current=review.find(caretLine(h));
    auto count=std::to_wstring(review.edits.size());
    std::wstring caption=L"共 "+count+L" 处修改";
    if(current>=0) {
        const auto& edit=review.edits[current];
        caption=std::to_wstring(current+1)+L" / "+count;
        auto range=[](int first,int n) {
            auto value=std::to_wstring(first);
            if(n>1)value+=L"–"+std::to_wstring(first+n-1);
            return value;
        };
        if(edit.deleted())caption+=L"    旧 "+range(lines[edit.first].oldLine,edit.deleted());
        if(edit.added()) {
            if(edit.deleted())caption+=L"   →";
            caption+=L"    新 "+range(lines[edit.insertions].newLine,edit.added());
        }
    }
    if(activeEdit!=current) {
        activeEdit=current;
        InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
    }
    if(text(h,REVIEW_INFO)!=caption) {
        set(h,REVIEW_INFO,caption);
        auto field=GetDlgItem(h,REVIEW_INFO);
        InvalidateRect(field,nullptr,FALSE);
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,field,OBJID_CLIENT,CHILDID_SELF);
    }
}
void drawReviewFrame(HWND h,HDC dc,int row,int x,int width,int top,int bottom) const {
    if(!reviewing || size_t(activeEdit)>=review.edits.size())return;
    const auto& edit=review.edits[activeEdit];
    int start=rowOf[edit.first],end=rowOf[edit.end-1];
    if(edit.deleted())end=std::max(end,rowOf[edit.insertions-1]);
    if(row<start || row>end)return;
    int edge=x+width;
    fill(dc,{edge-px(h,3),top,edge,bottom},accent);
    if(row==start)fill(dc,{x,top,edge,top+1},accent);
    if(row==end)fill(dc,{x,bottom-1,edge,bottom},accent);
}
void focusDiffRow(HWND h,int row) {
    auto list=GetDlgItem(h,PATCH_VIEW);
    resetText(list);
    SetFocus(list);
    side(split() && display[row].left<0);
    RECT rect{};GetClientRect(list,&rect);
    int height=std::max(1,int(send(h,PATCH_VIEW,LB_GETITEMHEIGHT)));
    int visible=std::max(1,int(rect.bottom)/height);
    int top=int(send(h,PATCH_VIEW,LB_GETTOPINDEX));
    send(h,PATCH_VIEW,LB_SETCURSEL,row);
    if(row<top+1 || row>=top+visible-1)
        send(h,PATCH_VIEW,LB_SETTOPINDEX,std::max(0,row-visible/3));
    InvalidateRect(list,nullptr,FALSE);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(PATCH_VIEW,LBN_SELCHANGE),LPARAM(list));
}
template<class Layout>
void reviewCommand(HWND h,int id,Layout layout) {
    if(transition.deadline || lineDrag.active() || textDrag || review.edits.empty())return;
    if(id==REVIEW_CLOSE) {
        if(!reviewing)return;
        reviewing=false;activeEdit=-1;
        SetFocus(GetDlgItem(h,PATCH_VIEW));
        layout();
        InvalidateRect(GetDlgItem(h,PATCH_VIEW),nullptr,FALSE);
        return;
    }
    int line=caretLine(h);
    int index=id==DIFF_REVIEW?review.find(line):-1;
    if(index<0)index=review.find(line,id==REVIEW_PREV?-1:1);
    if(!reviewing){reviewing=true;layout();}
    const auto& edit=review.edits[index];
    focusDiffRow(h,rowOf[edit.first]);
    updateReview(h);
    // A long line in the previous edit must not hide the next one.
    send(h,PATCH_VIEW,WM_HSCROLL,SB_LEFT);
}
bool reviewKey(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    if(msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN && msg!=WM_CHAR)return false;
    int id=GetDlgCtrlID(item);
    bool button=id>=REVIEW_PREV && id<=REVIEW_CLOSE;
    if((id!=PATCH_VIEW && !button) || transition.deadline || lineDrag.active() || textDrag ||
       !IsWindowVisible(item) || GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_MENU)<0)return false;
    if(button && w==VK_RETURN)return noticeKey(item,msg,w,l);
    if(msg==WM_CHAR)return !button && w==VK_TAB;
    bool reverse=GetKeyState(VK_SHIFT)<0;
    if(w==VK_TAB && !button && !tabRows.empty()) {
        int row=int(send(h,PATCH_VIEW,LB_GETCURSEL));
        int group=groupAt(row);
        if(group>=0)row=rowOf[groups[group].first];
        auto pos=reverse?std::lower_bound(tabRows.begin(),tabRows.end(),row):
                         std::upper_bound(tabRows.begin(),tabRows.end(),row);
        // Leave the outer dialog's normal tab order intact at either edge.
        if(reverse?pos==tabRows.begin():pos==tabRows.end())return false;
        if(msg==WM_KEYDOWN)focusDiffRow(h,reverse?*std::prev(pos):*pos);
        return true;
    }
    int command=0;
    if(w==VK_F7 && !review.edits.empty())command=reverse?REVIEW_PREV:REVIEW_NEXT;
    if(w==VK_ESCAPE && reviewing && !hasTextSelection())command=REVIEW_CLOSE;
    if(!command)return false;
    if(msg==WM_KEYDOWN && !(l&(1L<<30)))SendMessageW(h,WM_COMMAND,command,0);
    return true;
}
