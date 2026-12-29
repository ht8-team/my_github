// Use the normal PR picker and confirmation dialogs. Only the online responses
// are synthetic. The two PR refs and the source index are prepared by Git.
struct PullTreeDriver {
    enum Route { Detail, Keyboard, Context } route;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<PullTreeDriver*>(GetPropW(owner,L"PullTreeDriver"));
        if(!self)return;
        auto dlg=pickerTestPopup(owner);
        auto check=[&](bool ok,int line){
            if(ok)return;
            std::cerr<<"PR worktree failed at "<<line<<" route "<<self->route<<" step "<<self->step
                     <<" "<<toUtf8(text(dlg,INFO))<<" "<<toUtf8(text(owner,STATUS))<<std::endl;
            std::exit(418);
        };
        check(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
        bool upstream=self->route==Context;
        auto repo=upstream?"team/desktop-notes":"octo-lab/desktop";
        auto tip=desktop.branchTips.value(upstream?"upstream":"incoming","");
        auto target=upstream?L"upstream-pr-42":L"pr-42";
        auto ready=[&] {return IsWindowEnabled(GetDlgItem(dlg,IDOK))!=FALSE;};
        if(!self->step && GetDlgItem(dlg,PICKER_LIST)) {
            ++self->step;
            auto& picker=*reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
            check(picker.tabs() && picker.repo==repo && picker.accountId=="101" && !tip.empty(),__LINE__);
            send(dlg,PICKER_PULLS,BM_CLICK);
            auto page=PullDriver::page(43,3);
            page["pulls"][1]["sha"]=tip;
            picker.simulated.set_value(std::move(page));SendMessageW(dlg,WM_TIMER,2,0);
            check(picker.checks.task.valid(),__LINE__);
            picker.checks.simulated.set_value(PullDriver::outcomes(picker.checks));SendMessageW(dlg,WM_TIMER,3,0);
            set(dlg,QUERY,L"no matches here");
            SendMessageW(dlg,WM_COMMAND,PULL_TREE,0);
            check(IsWindowVisible(dlg) && picker.choice==-1,__LINE__);
            set(dlg,QUERY,L"#42");
            check(picker.selectedRow(dlg)==1 && send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
            if(self->route==Keyboard) {
                BYTE previous[256]{},keys[256]{};keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
                check(GetKeyboardState(previous) && SetKeyboardState(keys),__LINE__);
                send(dlg,QUERY,WM_KEYDOWN,'W');
                check(SetKeyboardState(previous)!=FALSE,__LINE__);
            } else SendMessageW(dlg,WM_COMMAND,upstream?PULL_TREE:IDOK,0);
            return;
        }
        if(self->step==1 && GetDlgItem(dlg,PULL_CHECKS)) {
            ++self->step;
            check(ready() && text(dlg,NEW_BRANCH)==target &&
                (IsDlgButtonChecked(dlg,PULL_TREE)==BST_CHECKED)==(self->route!=Detail) &&
                text(dlg,PULL_ROUTE).find(wide(repo))!=std::wstring::npos &&
                text(dlg,PULL_ROUTE).find(L"SOCKS5")!=std::wstring::npos,__LINE__);
            if(self->route==Detail) {
                send(dlg,PULL_TREE,BM_CLICK);check(text(dlg,IDOK)==L"抓取并继续…",__LINE__);
                send(dlg,PULL_TREE,BM_CLICK);check(text(dlg,IDOK)==L"检出分支",__LINE__);
                send(dlg,PULL_TREE,BM_CLICK);
            }
            set(dlg,NEW_BRANCH,L"main");check(!ready(),__LINE__);
            set(dlg,NEW_BRANCH,target);
            check(ready() && text(dlg,IDOK)==L"抓取并继续…" &&
                snapshot(dlg,upstream?L"pull-tree-upstream":L"pull-tree-detail"),__LINE__);
            send(dlg,IDOK,BM_CLICK);return;
        }
        if(!GetDlgItem(dlg,TREE_BRANCHES))return;
        auto form=reinterpret_cast<WorktreeForm*>(GetWindowLongPtrW(dlg,DWLP_USER));
        if(!form || form->task.valid() || form->pending || form->writing)return;
        if(self->step==2) {
            auto suggested=folderName(desktop.path)+(upstream?L"-upstream-42":L"-42");
            check(ready() && form->reviewing() && text(dlg,REPO_NAME)==suggested && text(dlg,NEW_BRANCH)==target &&
                !IsWindowVisible(GetDlgItem(dlg,TREE_BRANCHES)) && text(dlg,REPO_GUIDE)==wide(repo) &&
                form->request.at("plan").at("tip")==tip && form->request.at("pullBase").contains("parent")==upstream &&
                snapshot(dlg,upstream?L"pull-tree-upstream-create":L"pull-tree-create"),__LINE__);
            if(self->route==Detail) {
                ++self->step;set(dlg,NEW_BRANCH,L"incoming");return;
            }
            self->step=5;send(dlg,IDOK,BM_CLICK);return;
        }
        if(self->step==3) {
            check(ready() && form->request.at("plan").value("reuse",false),__LINE__);
            ++self->step;set(dlg,NEW_BRANCH,L"upstream");return;
        }
        check(self->step==4 && !ready() && form->error,__LINE__);
        ++self->step;send(dlg,IDCANCEL,BM_CLICK);
    }
};
bool pullTreeWindows(HWND h,bool night,const auto& settle) {
    auto fail=[&](int line){
        std::cerr<<"PR worktree window failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "<<desktop.version.dump()<<std::endl;
        return false;
    };
    auto main=std::filesystem::absolute(night?"pr-tree-dark":"pr-tree-light");
    desktop.open(h,utfPath(main));
    if(!settle() || desktop.staged!=1 || localView.worktrees.size()!=1)return fail(__LINE__);
    auto version=desktop.version;
    set(h,LOCAL_SUMMARY,L"审查前的草稿");
    for(auto route:{PullTreeDriver::Detail,PullTreeDriver::Keyboard,PullTreeDriver::Context}) {
        bool upstream=route==PullTreeDriver::Context;
        if(upstream) {
            Json parent={{"repo","team/desktop-notes"},{"branch","main"},{"id","202"},{"originId","101"}};
            if(!editLibrary(h,[&](auto& list){list.setParent(desktop.path,"octo-lab/desktop",nullptr,parent);}))return fail(__LINE__);
        }
        auto repo=desktop.contributionRepo();
        auto tip=desktop.branchTips.at(upstream?"upstream":"incoming");
        PullTreeDriver driver{route};
        if(!SetPropW(h,L"PullTreeDriver",&driver) || !SetTimer(h,127,40,PullTreeDriver::tick))return fail(__LINE__);
        SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
        KillTimer(h,127);RemovePropW(h,L"PullTreeDriver");
        if(driver.step!=5 || !settle())return fail(__LINE__);
        if(route==PullTreeDriver::Detail) {
            if(std::filesystem::exists(main.string()+"-42") || desktop.branchTips.contains("pr-42") ||
               mygh::local(desktop.path,{{"op","changes"}}).at("branchTips").contains("pr-42"))return fail(__LINE__);
        } else {
            if(desktop.version.at("branch")!=(upstream?"upstream-pr-42":"pr-42") || desktop.version.at("head")!=tip ||
               desktop.contributionRepo()!=repo || !rows.empty() || !text(h,LOCAL_SUMMARY).empty() ||
               localView.worktrees.size()!=(upstream?3u:2u))return fail(__LINE__);
            desktop.switchTree(h,localView.worktrees.front());
        }
        if(!settle() || desktop.version!=version || text(h,LOCAL_SUMMARY)!=L"审查前的草稿" ||
           desktop.staged!=1 || desktop.contributionRepo()!=repo)return fail(__LINE__);
    }
    std::cout<<"PASS PR worktree, fork and origin #42, cancellation and isolated index"<<std::endl;
    return true;
}
