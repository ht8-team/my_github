struct BranchTreeDriver {
    enum Route { Linked, Main, CancelRemoval, CancelSwitch, Checkout, Return, CopyLinked, CopyRemote } route;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+16000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<BranchTreeDriver*>(GetPropW(h,L"BranchTreeDriver"));
        if(!self)return;
        auto dlg=pickerTestPopup(h);
        auto check=[&](bool ok,int line) {
            if(ok)return;
            std::cerr<<"Branch worktree failed at "<<line<<" route "<<self->route<<" step "<<self->step
                <<" "<<toUtf8(text(h,STATUS))<<" "<<toUtf8(text(dlg,INFO))<<std::endl;
            std::exit(421);
        };
        check(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        auto route=self->route;
        auto branch=route==CopyRemote?L"origin/demo/remote":route==Linked || route==CopyLinked?L"feature/sidebar":
            route==Main || route==Return?L"main":L"archive";
        if(!self->step && GetDlgItem(dlg,PICKER_LIST)) {
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
            check(picker && picker->branchPanel(),__LINE__);
            if(route==Linked)check(snapshot(dlg,L"branch-worktrees"),__LINE__);
            set(dlg,QUERY,branch);
            auto pos=picker->selectedRow(dlg);
            check(send(dlg,PICKER_LIST,LB_GETCOUNT)==1 && size_t(pos)<picker->items.size() &&
                picker->entries.at(pos)==branch,__LINE__);
            const auto& item=picker->items.at(pos);
            if(route==CopyLinked || route==CopyRemote) {
                send(dlg,QUERY,WM_KEYDOWN,VK_F1);
                auto date=commitTime(Json{{"time",desktop.tipDates.at(desktop.version.value("head",""))}});
                check(picker->repoTips.visible && picker->repoTips.content.find(branch)!=std::wstring::npos &&
                    picker->repoTips.content.find(date)!=std::wstring::npos,__LINE__);
                ++self->step;
                if(route==CopyRemote)SendMessageW(dlg,WM_COMMAND,BRANCH_COPY_NAME,0);
                else {
                    send(dlg,QUERY,WM_KEYDOWN,VK_DOWN);
                    check(GetFocus()==GetDlgItem(dlg,PICKER_LIST),__LINE__);
                    BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
                    check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
                    send(dlg,PICKER_LIST,WM_KEYDOWN,'C');
                    check(SetKeyboardState(saved),__LINE__);
                }
                return;
            }
            if(route==Return)check(item.worktreePath.empty(),__LINE__);
            else {
                check(picker->branchTarget(pos).allows(BRANCH_COMPARE_LOCAL) && !item.worktreePath.empty() && item.unavailable==(route!=Linked && route!=Main),__LINE__);
                send(dlg,QUERY,WM_KEYDOWN,VK_F1);
                check(picker->repoTips.visible && picker->repoTips.content.find(item.worktreePath)!=std::wstring::npos,__LINE__);
                send(dlg,QUERY,WM_KEYDOWN,VK_ESCAPE);
                check(!picker->repoTips.visible && IsWindowVisible(dlg),__LINE__);
            }
            ++self->step;send(dlg,QUERY,WM_KEYDOWN,VK_RETURN);return;
        }
        if(GetDlgItem(dlg,TREE_INCLUDE)) {
            auto form=reinterpret_cast<ArchiveTreeForm*>(GetWindowLongPtrW(dlg,DWLP_USER));
            if(!form || form->task.valid() || form->writing)return;
            check(self->step==1 && (route==CancelRemoval || route==CancelSwitch || route==Checkout) &&
                !form->error && form->checkout.value("target","")=="archive" && text(dlg,IDOK)==L"移除并切换" &&
                GetFocus()==GetDlgItem(dlg,IDCANCEL) && text(dlg,TREE_STATE).find(L"archive")!=std::wstring::npos &&
                snapshot(dlg,L"worktree-remove-checkout"),__LINE__);
            ++self->step;send(dlg,route==CancelRemoval?IDCANCEL:IDOK,BM_CLICK);return;
        }
        if(GetDlgItem(dlg,SWITCH_BRING)) {
            check((route==Return && self->step==1) || ((route==CancelSwitch || route==Checkout) && self->step==2),__LINE__);
            check(text(dlg,SWITCH_BRING).find(branch)!=std::wstring::npos,__LINE__);
            ++self->step;
            if(route==CancelSwitch)send(dlg,IDCANCEL,BM_CLICK);
            else {send(dlg,SWITCH_BRING,BM_CLICK);send(dlg,IDOK,BM_CLICK);}
        }
    }
};
bool branchTreeWindows(HWND h,const auto& settle) {
    using Driver=BranchTreeDriver;
    auto fail=[&](int line) {
        std::cerr<<"Branch worktree window failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "
                 <<desktop.version.dump()<<" "<<localView.worktrees.dump()<<std::endl;return false;
    };
    auto run=[&](Driver::Route route,int steps) {
        Driver driver{route};
        if(!SetPropW(h,L"BranchTreeDriver",&driver) || !SetTimer(h,130,40,Driver::tick))return false;
        SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
        bool ok=settle() && driver.step==steps;
        KillTimer(h,130);RemovePropW(h,L"BranchTreeDriver");
        return ok;
    };
    auto restore=[&] {
        ArchiveTreeDriver driver{ArchiveTreeDriver::RestoreMissing};
        if(!SetPropW(h,L"ArchiveTreeDriver",&driver) || !SetTimer(h,129,40,ArchiveTreeDriver::tick))return false;
        SendMessageW(h,WM_COMMAND,TREE_RESTORE,0);
        KillTimer(h,129);RemovePropW(h,L"ArchiveTreeDriver");
        return driver.step==2 && settle() && !hasTreeArchives() && localView.worktrees.size()==4;
    };
    auto main=desktop.path;
    auto original=desktop.version;
    auto back=[&] {return desktop.path==main && desktop.version==original &&
        text(h,LOCAL_SUMMARY)==L"主工作树的草稿" && rows.size()==1 && localView.stashes.empty();};
    for(auto route:{Driver::CopyLinked,Driver::CopyRemote}) {
        if(!run(route,1) || !back() || !OpenClipboard(h))return fail(__LINE__);
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
        bool exact=value && std::wstring_view(value)==(route==Driver::CopyLinked?L"feature/sidebar":L"origin/demo/remote");
        if(value)GlobalUnlock(memory);
        EmptyClipboard();CloseClipboard();
        if(!exact)return fail(__LINE__);
    }
    if(!run(Driver::Linked,1) || desktop.path==main || desktop.version.at("branch")!="feature/sidebar" ||
       desktop.staged!=1 || text(h,LOCAL_SUMMARY)!=L"仅留在侧栏分支" || !run(Driver::Main,1) || !back())return fail(__LINE__);
    if(!run(Driver::CancelRemoval,2) || !back() || hasTreeArchives() || localView.worktrees.size()!=4)return fail(__LINE__);
    if(!run(Driver::CancelSwitch,3) || !back() || !hasTreeArchives() || localView.worktrees.size()!=3 ||
       !restore() || !back())return fail(__LINE__);
    if(!run(Driver::Checkout,3) || desktop.path!=main || desktop.version.at("branch")!="archive" ||
       rows.size()!=1 || !hasTreeArchives() || !run(Driver::Return,2) || !back() || !restore() || !back())return fail(__LINE__);
    std::cout<<"PASS branch worktree routing, copy local and remote names, isolated edits, missing confirmation, cancellation and resumed checkout"<<std::endl;
    return true;
}
