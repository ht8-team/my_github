struct BranchStartDriver {
    bool first,done=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Branch start dialog failed at "<<line<<std::endl;std::exit(370);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<BranchStartDriver*>(GetPropW(owner,L"BranchStartDriver"));
        if(!driver || driver->done)return;
        check(GetTickCount64()<driver->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,NEW_BRANCH))return;
        auto ready=[&]{return IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE;};
        check(!ready(),__LINE__);
        if(driver->first) {
            check(text(h,NEW_BRANCH)==L"main",__LINE__);
            set(h,NEW_BRANCH,L"trunk");
            check(ready() && snapshot(h,L"branch-initial"),__LINE__);
        } else {
            RECT bounds{};GetClientRect(GetDlgItem(h,PICK_START),&bounds);
            check(bounds.bottom==3*send(h,PICK_START,LB_GETITEMHEIGHT),__LINE__);
            auto view=reinterpret_cast<BranchStart*>(GetWindowLongPtrW(h,DWLP_USER));
            check(view && view->choices.size()==3 && view->index==0 &&
                  view->choices.at(0).base.at("name")=="main" && view->choices.at(1).base.at("name")=="work/topic",__LINE__);
            for(auto name:{L"refs/heads/no",L"@",L"main",L"work",L"work/topic/other"}) {
                set(h,NEW_BRANCH,name);check(!ready(),__LINE__);
            }
            set(h,NEW_BRANCH,L"stable");
            check(ready() && text(h,INFO).find(L"同名")!=std::wstring::npos,__LINE__);
            set(h,NEW_BRANCH,L"feature/navigation");
            check(ready() && snapshot(h,L"branch-start"),__LINE__);
            SetFocus(GetDlgItem(h,PICK_START));
            send(h,PICK_START,WM_KEYDOWN,VK_DOWN,0);
            check(view->index==1 && text(h,INFO).find(L"相同")!=std::wstring::npos,__LINE__);
            send(h,PICK_START,WM_KEYDOWN,VK_DOWN,0);
            check(view->index==2 && view->choices.at(2).base.at("kind")=="origin" &&
                ready() && snapshot(h,L"branch-origin"),__LINE__);
        }
        driver->done=true;send(h,IDOK,BM_CLICK);
    }
};
bool branchStartWindows(HWND h,bool night,const auto& settle) {
    auto fail=[](int line){std::cerr<<"Branch start flow failed at "<<line<<std::endl;return false;};
    for(bool first:{true,false}) {
        desktop.open(h,std::string(first?"initial-":"base-")+(night?"dark":"light"));
        if(!settle() || first!=initialBranch() || !canNewBranch())return fail(__LINE__);
        if(first)set(h,LOCAL_SUMMARY,L"首次提交草稿");
        auto before=desktop.version;
        BranchStartDriver driver{first};
        if(!SetPropW(h,L"BranchStartDriver",&driver) || !SetTimer(h,111,40,BranchStartDriver::tick))return fail(__LINE__);
        menuCommand(h,NEW_BRANCH);
        KillTimer(h,111);RemovePropW(h,L"BranchStartDriver");
        if(!driver.done || !settle())return fail(__LINE__);
        if(first) {
            if(desktop.version.at("branch")!="trunk" || !initialBranch() || desktop.version.at("index")!=before.at("index") ||
               text(h,LOCAL_SUMMARY)!=L"首次提交草稿")return fail(__LINE__);
            set(h,LOCAL_SUMMARY,L"");
        } else if(desktop.version.at("branch")!="feature/navigation" || desktop.version.at("head")!=desktop.trackingTips.at("origin/stable") ||
                  desktop.branchTips.at("work/topic")!=before.at("head") || !rows.empty())return fail(__LINE__);
    }
    return true;
}
