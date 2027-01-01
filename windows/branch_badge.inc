// One native tab stop owns the badge. The branch dropdown and its modal
// toolbar replica reserve exactly the same space as the button.
namespace pullBadge {
using Badge=BranchPullIndex::Badge;
bool hasStatus(const Badge& b) {
    return !b.state.empty() && b.state!="none" && b.state!="unknown" && b.state!="anonymous";
}
std::wstring name(const Badge& b) {
    if(b.count>1)return L"查看当前分支的 "+displayCount(b.count)+L" 个拉取请求";
    auto value=(branchPulls.canInspect()?L"查看拉取请求检查  ":L"查看拉取请求  ")+b.caption();
    if(!b.state.empty())value+=L"  ·  "+checkLabel(b.state);
    return value;
}
RECT bounds(HWND h,HDC dc,int width,int mid,const Badge& b) {
    auto u=[&](int n){return px(h,n);};
    int right=width-u(26),half=std::max(u(12),(uiFonts(h).metrics.compact+u(4))/2);
    int left=right-labelWidth(dc,b.caption(),uiFonts(h).compactBold)-u(hasStatus(b)?38:20);
    int gap=u(8),start=u(36);
    if(left<start+gap+labelWidth(dc,L"当前分支",uiFonts(h).smallFont))return {};
    // Prefer the centered badge. Move it beside the smaller label only
    // when that frees room for a branch name that would otherwise elide.
    if(labelWidth(dc,text(h,BRANCH_PICK),uiFonts(h).compactBold)>left-gap-start)
        return {left,u(2),right,mid-u(2)};
    return {left,mid-half,right,mid+half};
}
void pill(HWND h,HDC dc,RECT box,const Badge& b,bool open,bool hot,bool down,bool focus) {
    auto u=[&](int n){return px(h,n);};
    auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    auto bg=open?highlight:down?RGB(39,47,57):hot?RGB(84,97,113):RGB(67,78,92);
    SetDCPenColor(dc,focus?white:bg);SetDCBrushColor(dc,bg);
    int diameter=box.bottom-box.top;
    RoundRect(dc,box.left,box.top,box.right,box.bottom,diameter,diameter);
    SelectObject(dc,pen);SelectObject(dc,brush);
    if(hasStatus(b)) {
        checkIcon(dc,box.right-u(22),(box.top+box.bottom)/2-u(7),u(14),b.state,false,!open);
        box.right-=u(18);
    }
    label(dc,box,b.caption(),uiFonts(h).compactBold,open?ink:white,DT_CENTER);
}
void clearTip(HWND item) {
    if(listTips.list==item)listTips.clear();
}
void describe(HWND h,HWND item) {
    auto b=branchPulls.current();
    if(!b)return;
    auto hint=name(*b)+L"\r\n"+wide(desktop.contributionRepo())+L"    ·    origin/"+
        wide(BranchTarget{desktop.version.value("branch","")}.upstream());
    hint+=branchPulls.canInspect()?L"\r\nEnter  查看检查":L"\r\nEnter  查看相关请求";
    if(b->count==1)hint+=L"    Ctrl+C  复制链接";
    listTips.clear();listTips.list=item;
    RECT box{};GetClientRect(item,&box);
    listTips.show(item,-1,{0,box.bottom},std::move(hint));
}
}

void layoutBranchBadge(HWND h) {
    auto item=GetDlgItem(h,BRANCH_BADGE),branch=GetDlgItem(h,BRANCH_PICK);
    auto b=branchPulls.current();
    RECT box{};
    if(b && !cloning.job && !branchProgress.visible()) {
        RECT anchor{};GetWindowRect(branch,&anchor);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&anchor),2);
        auto dc=GetDC(h);
        box=pullBadge::bounds(h,dc,anchor.right-anchor.left,(anchor.bottom-anchor.top)/2,*b);
        ReleaseDC(h,dc);
        OffsetRect(&box,anchor.left,anchor.top);
    }
    if(!b || IsRectEmpty(&box)) {
        pullBadge::clearTip(item);
        if(GetFocus()==item && IsWindowEnabled(h) && IsWindowEnabled(branch))SetFocus(branch);
        ShowWindow(item,SW_HIDE);
        if(GetWindowTextLengthW(item))set(h,BRANCH_BADGE,L"");
        return;
    }
    auto name=pullBadge::name(*b);
    if(text(h,BRANCH_BADGE)!=name) {
        pullBadge::clearTip(item);
        set(h,BRANCH_BADGE,name);
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,item,OBJID_CLIENT,CHILDID_SELF);
    }
    SetWindowPos(item,nullptr,box.left,box.top,box.right-box.left,box.bottom-box.top,
                 SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
    InvalidateRect(item,nullptr,FALSE);
}

bool paintBranchBadge(HWND h,HDC dc,RECT& caption,int mid,bool open) {
    auto b=branchPulls.current();
    if(!b)return false;
    auto box=pullBadge::bounds(h,dc,caption.right+px(h,24),mid,*b);
    if(!IsRectEmpty(&box)) {
        // During a foldout the non-activating replica covers both controls.
        if(open || GetPropW(GetDlgItem(h,REPOSITORY),L"MyGitHub.Foldout") ||
           GetPropW(GetDlgItem(h,WORKTREE_PICK),L"MyGitHub.Foldout"))
            pullBadge::pill(h,dc,box,*b,open,false,false,false);
        if(box.bottom>caption.top)caption.right=box.left-px(h,8);
    }
    return true;
}
void drawBranchBadge(HWND h,const DRAWITEMSTRUCT& d,bool hot,bool hit) {
    bool open=GetPropW(GetDlgItem(h,BRANCH_PICK),L"MyGitHub.Foldout")!=nullptr;
    fill(d.hDC,d.rcItem,open?surface:hovered==GetDlgItem(h,BRANCH_PICK)?RGB(52,60,70):toolbar);
    if(auto b=branchPulls.current())
        pullBadge::pill(h,d.hDC,d.rcItem,*b,open,hot,hit,GetFocus()==d.hwndItem);
}
bool branchBadgeReady(HWND h) {
    auto b=branchPulls.current();
    auto item=GetDlgItem(h,BRANCH_BADGE);
    return b && !desktop.busy() && !cloning.job && IsWindowVisible(item) && IsWindowEnabled(item) &&
           text(h,BRANCH_BADGE)==pullBadge::name(*b) && !BranchTarget{desktop.version.value("branch","")}.upstream().empty();
}
bool branchBadgeInput(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    bool badge=GetDlgCtrlID(item)==BRANCH_BADGE;
    if(!badge && (msg==WM_MOUSELEAVE || (msg==WM_MOUSEMOVE && hovered!=item)))
        InvalidateRect(GetDlgItem(h,BRANCH_BADGE),nullptr,FALSE);
    if(msg==WM_MOUSELEAVE || msg==WM_KILLFOCUS || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN ||
       msg==WM_SIZE || msg==WM_SHOWWINDOW || msg==WM_ENABLE || msg==WM_DESTROY ||
       (msg==WM_SETTEXT && (badge || !branchProgress.visible())))
        pullBadge::clearTip(item);
    if(branchProgress.visible())return false;
    if(msg==WM_MOUSEMOVE && hovered!=item) {
        TRACKMOUSEEVENT track{sizeof track,TME_HOVER|TME_LEAVE,item,500};
        TrackMouseEvent(&track);
    }
    if(!badge) {
        bool help=(msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && w==VK_F1 && GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0;
        bool dismiss=w==VK_ESCAPE && listTips.visible && listTips.list==item;
        if(msg==WM_GETDLGCODE && (help || dismiss))return true;
        if(msg==WM_KEYDOWN && dismiss){listTips.clear();return true;}
        if(msg==WM_MOUSEHOVER || (msg==WM_KEYDOWN && help)) {
            auto branch=text(h,BRANCH_PICK);
            RECT box{};GetClientRect(item,&box);
            auto dc=GetDC(item);
            bool clipped=labelWidth(dc,branch,uiFonts(h).compactBold)>box.right-px(h,36)-px(h,24);
            ReleaseDC(item,dc);
            if(!branch.empty() && (clipped || msg==WM_KEYDOWN)) {
                if(!localView.detached && !localView.externalSequence() && desktop.version.is_object()) {
                    auto ref=BranchTarget{desktop.version.value("branch","")}.upstream();
                    if(!ref.empty())branch+=L"\r\n跟踪  origin/"+wide(ref);
                }
                listTips.clear();listTips.list=item;
                listTips.show(item,-1,{px(h,16),box.bottom},std::move(branch));
            }
            return msg==WM_KEYDOWN;
        }
    }
    if(badge && msg==WM_MOUSEHOVER && branchBadgeReady(h))pullBadge::describe(h,item);
    if(msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN)return false;
    bool plain=GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_MENU)>=0 && GetKeyState(VK_SHIFT)>=0;
    bool copy=badge && w=='C' && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0 && GetKeyState(VK_SHIFT)>=0;
    bool move=plain && w==(badge?VK_LEFT:VK_RIGHT);
    bool activate=badge && plain && (w==VK_RETURN || w==VK_SPACE);
    if(!move && !activate && !copy && !(badge && plain && (w==VK_F1 || w==VK_ESCAPE)))return false;
    if(!branchBadgeReady(h))return false;
    if(msg==WM_GETDLGCODE || (l&(1L<<30)))return true;
    bool showing=listTips.visible && listTips.list==item;
    pullBadge::clearTip(item);
    if(move || (w==VK_ESCAPE && !showing))SetFocus(GetDlgItem(h,badge?BRANCH_PICK:BRANCH_BADGE));
    else if(w==VK_F1)pullBadge::describe(h,item);
    else if(copy) {
        BranchTarget target{desktop.version.value("branch","")};
        if(target.allows(BRANCH_PULL_COPY))target.run(h,BRANCH_PULL_COPY);
        else set(h,STATUS,L"此分支有多个拉取请求，请在列表中选择要复制的链接。");
    } else if(activate)send(h,BRANCH_BADGE,BM_CLICK);
    return true;
}
