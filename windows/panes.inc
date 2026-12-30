// Keep logical widths separate from the widths that currently fit on screen.
// Only explicit user adjustments change a preference.
enum class Pane { sidebar,history,stash,tree,branch,sync,pullFiles,syncFiles };
struct PaneWidths {
    int lastControl=0,pullFiles=250,syncFiles=250;
    int side=250,history=250,stash=250,tree=230,branch=230,sync=230;
    RECT treeGrip{},branchGrip{},syncGrip{};
    int branchWidth=0,syncWidth=0,treeWidth=0;
    struct Spec {
        int PaneWidths::*setting;
        const wchar_t* key;
        int standard,minimum,reserve;
        const wchar_t* reset;
    };
    static Spec spec(Pane pane) {
        // Leave room for the next toolbar action or both diff gutters.
        switch(pane) {
        case Pane::tree:return {&PaneWidths::tree,L"WorktreeButton",230,170,460,L"重置工作树按钮宽度"};
        case Pane::branch:return {&PaneWidths::branch,L"BranchButton",230,230,230,L"重置分支按钮宽度"};
        case Pane::sync:return {&PaneWidths::sync,L"SyncButton",230,230,0,L"重置同步按钮宽度"};
        case Pane::pullFiles:return {&PaneWidths::pullFiles,L"PullRequestFiles",250,172,368,L"重置文件栏宽度"};
        case Pane::syncFiles:return {&PaneWidths::syncFiles,L"SyncFiles",250,172,368,L"重置文件栏宽度"};
        case Pane::history:return {&PaneWidths::history,L"HistoryFiles",250,145,376,L"重置文件栏宽度"};
        case Pane::stash:return {&PaneWidths::stash,L"StashedFiles",250,145,376,L"重置文件栏宽度"};
        default:return {&PaneWidths::side,L"Sidebar",250,220,518,L"重置侧栏宽度"};
        }
    }
    int& value(Pane pane){return this->*spec(pane).setting;}
    static constexpr int limit=16384;
#ifdef MYGH_SCREEN_FIXTURE
    std::wstring key;
#else
    std::wstring key=L"Software\\MyGitHub\\Layout";
#endif
    void load() {
        for(auto pane:{Pane::sidebar,Pane::history,Pane::stash,Pane::tree,Pane::branch,Pane::sync,Pane::pullFiles,Pane::syncFiles}) {
            DWORD width=0,bytes=sizeof(width);
            value(pane)=!key.empty() && RegGetValueW(HKEY_CURRENT_USER,key.c_str(),spec(pane).key,
                RRF_RT_REG_DWORD,nullptr,&width,&bytes)==ERROR_SUCCESS &&
                width>=DWORD(spec(pane).minimum) && width<=limit?int(width):spec(pane).standard;
        }
    }
    void save(Pane pane) {
        if(key.empty())return;
        DWORD width=value(pane);
        if(width==spec(pane).standard)RegDeleteKeyValueW(HKEY_CURRENT_USER,key.c_str(),spec(pane).key);
        else RegSetKeyValueW(HKEY_CURRENT_USER,key.c_str(),spec(pane).key,REG_DWORD,&width,sizeof(width));
    }
    int fit(HWND h,Pane pane,int available) {
        int low=px(h,spec(pane).minimum);
        return std::clamp(px(h,value(pane)),low,std::max(low,available-px(h,spec(pane).reserve)));
    }
    Pane files() const {return localLog?Pane::history:Pane::stash;}
    Pane active(int control) const {
        if(control==WORKTREE_PICK && treeWidth)return Pane::tree;
        if(control==BRANCH_PICK || control==BRANCH_BADGE)return Pane::branch;
        if(control==RELOAD || control==SYNC_MORE)return Pane::sync;
        return control==LOG_FILES && fileDivider.right?files():Pane::sidebar;
    }
    int displayed(Pane pane) const {
        if(pane==Pane::tree)return treeWidth;
        if(pane==Pane::branch)return branchWidth;
        if(pane==Pane::sync)return syncWidth;
        return pane==Pane::sidebar?divider.left:localView.filesWidth;
    }
    bool toolbarGrip(POINT point) const {
        return PtInRect(&treeGrip,point) || PtInRect(&branchGrip,point) || PtInRect(&syncGrip,point);
    }
    void resize(HWND h,Pane pane,int width) {
        RECT r{};GetClientRect(h,&r);
        int start=pane==Pane::sidebar?0:pane==Pane::tree?divider.left:pane==Pane::branch?divider.left+treeWidth:
                  pane==Pane::sync?divider.left+treeWidth+branchWidth:divider.right;
        int space=r.right-start-px(h,spec(pane).reserve);
        int upper=std::clamp(unpx(h,space),spec(pane).minimum,limit);
        int next=std::clamp(width,spec(pane).minimum,upper);
        if(next!=value(pane)){value(pane)=next;arrange(h);}
    }
    void step(HWND h,Pane pane,int delta) {
        if(delta) {
            int current=unpx(h,displayed(pane));
            if(delta>0 && current<value(pane))return;
            resize(h,pane,current+delta);
        } else {value(pane)=spec(pane).standard;arrange(h);}
        save(pane);
    }
} panes;

struct DividerDrag {
    bool active=false,online=false;
    Pane pane=Pane::sidebar;
    int startX=0,original=0,visible=0;
    bool begin(HWND h,LPARAM l,bool reset) {
        POINT point{short(LOWORD(l)),short(HIWORD(l))};
        bool files=PtInRect(&fileDivider,point)!=FALSE;
        bool branch=PtInRect(&panes.branchGrip,point)!=FALSE,sync=PtInRect(&panes.syncGrip,point)!=FALSE;
        bool tree=PtInRect(&panes.treeGrip,point)!=FALSE;
        if(!files && !tree && !branch && !sync && !PtInRect(&divider,point))return false;
        online=!localMode;
        pane=tree?Pane::tree:branch?Pane::branch:sync?Pane::sync:files?panes.files():Pane::sidebar;
        if(reset) {
            if(online){splitPercent=32;arrange(h);}
            else panes.step(h,pane,0);
            return true;
        }
        startX=point.x;
        original=online?splitPercent:panes.value(pane);
        visible=panes.displayed(pane);
        SetCapture(h);active=GetCapture()==h;
        return active;
    }
    void move(HWND h,int x) {
        if(online) {
            splitPercent=std::clamp(100*(x-splitStart)/splitWidth,24,72);
            arrange(h);
        } else if(x!=startX)panes.resize(h,pane,unpx(h,visible+x-startX));
        else if(panes.value(pane)!=original){panes.value(pane)=original;arrange(h);}
    }
    void finish(HWND h,bool commit) {
        if(!std::exchange(active,false))return;
        if(GetCapture()==h)ReleaseCapture();
        if(!commit) {
            if(online)splitPercent=original;
            else panes.value(pane)=original;
            arrange(h);
        } else if(!online && original!=panes.value(pane))panes.save(pane);
    }
} dividerDrag;
