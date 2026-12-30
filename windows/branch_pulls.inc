// Project only the numbers and checks from an explicit pull request read.
// No titles, bodies, profile credentials or server-provided links survive.
struct BranchPullIndex {
    struct Badge {
        std::string number,sha,state;
        size_t count=0;
        std::wstring caption() const {
            return count>1?displayCount(count)+L" PR":L"#"+wide(number);
        }
    };
    std::map<std::string,Badge> entries;
    std::string folder,owner,origin,base;
    ULONGLONG expires=0;
    RECT hit{};
    bool pressed=false;
    bool bound() const {
        return localMode && expires>GetTickCount64() && owner==recentOwner() && folder==desktop.path &&
               origin==desktop.origin.value("repo","") && base==desktop.contributionRepo();
    }
    const Badge* find(const std::string& ref) const {
        auto it=entries.find(ref);
        return it!=entries.end() && bound()?&it->second:nullptr;
    }
    const Badge* current() const {
        if(entries.empty() || !localMode || localView.detached || localView.externalRebase() || !desktop.version.is_object())return nullptr;
        return find(desktop.originBranches.value(desktop.version.value("branch",""),""));
    }
    void invalidate(HWND h) {
        auto button=GetDlgItem(h,BRANCH_PICK);
        if(!button)return;
        InvalidateRect(button,nullptr,FALSE);
        if(auto foldout=GetPropW(button,L"MyGitHub.Foldout"))
            InvalidateRect(HWND(foldout),nullptr,FALSE);
    }
    void expire(HWND h) {
        if(expires && !bound()){
            if(pressed && GetCapture()==GetDlgItem(h,BRANCH_PICK))ReleaseCapture();
            *this={};invalidate(h);
        }
    }
    void refresh(HWND h,const std::string& scope) {
        if(!bound() || scope.empty())*this={};
        else entries.erase(scope);
        invalidate(h);
    }
    template<class Rows>
    void record(HWND h,const std::string& scope,const Rows& rows,const Json& checks) {
        refresh(h,scope);
        owner=recentOwner();folder=desktop.path;
        origin=desktop.origin.value("repo","");base=desktop.contributionRepo();
        if(!expires)expires=GetTickCount64()+300000;
        for(const auto& row:rows) {
            auto& pr=row.data;
            auto ref=pr.value("headRef",""),source=pr.value("headRepo","");
            if(ref.empty() || (!scope.empty() && scope!=ref) || !desktop.trackingTips.contains("origin/"+ref) ||
               source.size()!=origin.size() || source.find('\0')!=source.npos || _stricmp(source.c_str(),origin.c_str())!=0)continue;
            auto id=pr.value("number","");
            if(id.empty() || id.find_first_not_of("0123456789")!=id.npos)continue;
            if(entries.size()>=512 && !entries.contains(ref))continue;
            auto& badge=entries[ref];
            if(++badge.count==1) {
                badge.number=id;badge.sha=pr.value("sha","");
                if(checks.contains(badge.sha))badge.state=checks.at(badge.sha).value("state","");
            } else badge.state.clear();
        }
    }
    void updateChecks(HWND h,const Json& checks) {
        if(!bound())return;
        for(auto& [ref,badge]:entries)
            if(badge.count==1 && checks.contains(badge.sha))badge.state=checks.at(badge.sha).value("state","");
        invalidate(h);
    }
    bool canInspect() const {
        auto badge=current();
        return badge && badge->count==1 && selected>=0 && !accounts.at(selected).contains("sshRepo");
    }
    bool input(HWND item,UINT msg,LPARAM l) {
        if(msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE)pressed=false;
        if(msg!=WM_LBUTTONDOWN && msg!=WM_LBUTTONUP && msg!=WM_LBUTTONDBLCLK)return false;
        bool inside=PtInRect(&hit,POINT{short(LOWORD(l)),short(HIWORD(l))}) && current();
        if(msg!=WM_LBUTTONUP && inside){pressed=true;SetCapture(item);return true;}
        if(msg==WM_LBUTTONUP && pressed) {
            pressed=false;
            if(GetCapture()==item)ReleaseCapture();
            if(inside)PostMessageW(GetParent(item),WM_COMMAND,canInspect()?BRANCH_CHECKS:BRANCH_PULLS,0);
            return true;
        }
        return false;
    }
} branchPulls;
void clearBranchPulls(){branchPulls={};}
bool paintBranchBadge(HWND h,HDC dc,RECT& caption,int mid,bool open) {
    branchPulls.hit={};
    auto badge=branchPulls.current();
    if(!badge)return false;
    auto u=[&](int n){return px(h,n);};
    auto value=badge->caption();
    bool status=!badge->state.empty() && badge->state!="none" && badge->state!="unknown";
    int width=labelWidth(dc,value,uiFonts(h).compactBold)+u(status?36:18);
    if(caption.right-caption.left-width<u(55))return true;
    RECT box{caption.right-width,mid-u(11),caption.right,mid+u(11)};
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,open?highlight:RGB(67,78,92));
    RoundRect(dc,box.left,box.top,box.right,box.bottom,u(20),u(20));
    SelectObject(dc,pen);SelectObject(dc,brush);
    branchPulls.hit=box;
    if(status) {
        checkIcon(dc,box.right-u(22),mid-u(7),u(14),badge->state,false,!open);
        box.right-=u(18);
    }
    label(dc,box,value,uiFonts(h).compactBold,open?ink:white,DT_CENTER);
    caption.right-=width+u(8);
    return true;
}
