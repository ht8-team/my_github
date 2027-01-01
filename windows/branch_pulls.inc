// Project only the numbers and checks from an explicit pull request read.
// No titles, bodies, profile credentials or server-provided links survive.
void updatePullSuggestions(HWND h);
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
    bool bound() const {
        return localMode && expires>GetTickCount64() && owner==recentOwner() && folder==desktop.path &&
               origin==desktop.origin.value("repo","") && base==desktop.contributionRepo();
    }
    const Badge* find(const std::string& ref) const {
        auto it=entries.find(ref);
        return it!=entries.end() && bound() && desktop.trackingTips.contains("origin/"+ref)?&it->second:nullptr;
    }
    const Badge* current() const {
        if(entries.empty() || !localMode || localView.detached || localView.externalSequence() || !desktop.version.is_object())return nullptr;
        return find(desktop.originBranches.value(desktop.version.value("branch",""),""));
    }
    void invalidate(HWND h) {
        auto button=GetDlgItem(h,BRANCH_PICK);
        if(!button)return;
        layoutBranchBadge(h);
        InvalidateRect(button,nullptr,FALSE);
        if(auto foldout=GetPropW(button,L"MyGitHub.Foldout"))
            InvalidateRect(HWND(foldout),nullptr,FALSE);
    }
    void expire(HWND h) {
        if(expires && !bound()){
            *this={};invalidate(h);updatePullSuggestions(h);
        }
    }
    void resetScope(const std::string& scope) {
        if(!bound() || scope.empty())*this={};
        else entries.erase(scope);
    }
    void refresh(HWND h,const std::string& scope) {
        resetScope(scope);
        invalidate(h);updatePullSuggestions(h);
    }
    template<class Rows>
    void record(HWND h,const std::string& scope,const Rows& rows,const Json& checks) {
        resetScope(scope);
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
        invalidate(h);updatePullSuggestions(h);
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
} branchPulls;
bool hasCurrentPull(){return branchPulls.current()!=nullptr;}
void clearBranchPulls(){branchPulls={};}
