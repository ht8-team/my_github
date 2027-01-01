// Both refs are named origin/dual in the branch picker. The existing
// tree-source fixture gives them different tips so checking the text alone
// cannot accidentally pass the remote case with a local preview.
struct WorktreeSourceDriver {
    bool tracking;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(ok)return;
        std::cerr<<"Branch to worktree source failed at "<<line<<std::endl;
        std::exit(515);
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<WorktreeSourceDriver*>(GetPropW(owner,L"WorktreeSourceDriver"));
        if(!self || self->step==3)return;
        auto dlg=pickerTestPopup(owner);
        auto require=[&](bool ok,int line) {
            if(!ok)std::cerr<<"Tracking="<<self->tracking<<" step="<<self->step
                            <<" preview="<<toUtf8(text(dlg,INFO))<<std::endl;
            check(ok,line);
        };
        require(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
        if(!self->step && GetDlgItem(dlg,PICKER_LIST)) {
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
            require(picker && picker->branchPanel(),__LINE__);
            set(dlg,QUERY,L"origin/dual");
            require(send(dlg,PICKER_LIST,LB_GETCOUNT)==2,__LINE__);
            int choice=-1;
            for(int row=0;row<2;++row) {
                auto index=send(dlg,PICKER_LIST,LB_GETITEMDATA,row);
                require(size_t(index)<picker->entries.size() && picker->entries.at(index)==L"origin/dual",__LINE__);
                if((size_t(index)>=picker->localCount)==self->tracking)choice=row;
            }
            require(choice>=0 && send(dlg,PICKER_LIST,LB_SETCURSEL,choice)==choice,__LINE__);
            SetFocus(GetDlgItem(dlg,PICKER_LIST));
            ++self->step;SendMessageW(dlg,WM_COMMAND,TREE_NEW,0);return;
        }
        if(!GetDlgItem(dlg,TREE_BRANCHES))return;
        auto form=reinterpret_cast<WorktreeForm*>(GetWindowLongPtrW(dlg,DWLP_USER));
        if(!form || form->pending || form->task.valid())return;
        auto mode=self->tracking?"origin":"local";
        auto target=self->tracking?"dual":"origin/dual";
        auto& tip=(self->tracking?desktop.trackingTips:desktop.branchTips).at("origin/dual");
        const auto& request=form->request;
        require(!form->writing && !form->error && !form->listed && IsWindowEnabled(GetDlgItem(dlg,IDOK)) &&
                text(dlg,NEW_BRANCH)==L"origin/dual" && form->hints.remoteChoice==self->tracking &&
                request.contains("plan") && request.at("mode")==mode && request.at("target")==target &&
                request.at("expectedTip")==tip && request.at("plan").at("tip")==tip &&
                request.at("plan").at("mode")==mode && request.at("plan").at("branch")==target &&
                !request.value("confirmed",false),__LINE__);
        if(self->step==1) {
            require(text(dlg,REPO_NAME)==(self->tracking?L"notes-dual":L"notes-origin-dual") &&
                    text(dlg,INFO).find(self->tracking?L"跟踪  origin/dual":L"本地分支  origin/dual")!=std::wstring::npos &&
                    snapshot(dlg,self->tracking?L"worktree-source-remote":L"worktree-source-local"),__LINE__);
            send(dlg,TREE_BRANCHES,BM_CLICK);
            auto row=send(dlg,HINT_LIST,LB_GETCURSEL);
            const auto& hints=form->hints;
            require(hints.open && size_t(row)<hints.rows.size(),__LINE__);
            const auto& entry=hints.entries.at(hints.rows.at(row));
            require(entry.name==L"origin/dual" && entry.remote==self->tracking,__LINE__);
            SetFocus(GetDlgItem(dlg,REPO_NAME));
            ++self->step;set(dlg,REPO_NAME,L"cancel-tree");return;
        }
        require(self->step==2 && text(dlg,REPO_LOCATION).ends_with(L"cancel-tree"),__LINE__);
        ++self->step;send(dlg,IDCANCEL,BM_CLICK);
    }
};
void worktreeSourceWindows(HWND h,bool night,const auto& settle) {
    using Driver=WorktreeSourceDriver;
    auto saved=repoLibrary;
    const auto parent=std::filesystem::absolute(night?"tree-source-dark":"tree-source-light");
    const auto source=utfPath(parent/"notes");
    desktop.open(h,source);
    Driver::check(settle() && desktop.path==source && desktop.version.at("branch")=="trunk" &&
                  desktop.branchTips.at("origin/dual")!=desktop.trackingTips.at("origin/dual"),__LINE__);
    const auto version=desktop.version,trees=localView.worktrees;
    const auto original=desktop.draft(h);
    set(h,LOCAL_SUMMARY,L"保留起点仓库的草稿");
    const auto draft=desktop.draft(h);
    for(bool tracking:{false,true}) {
        Driver driver{tracking};
        Driver::check(SetPropW(h,L"WorktreeSourceDriver",&driver) && SetTimer(h,294,40,Driver::tick),__LINE__);
        SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
        KillTimer(h,294);RemovePropW(h,L"WorktreeSourceDriver");
        Driver::check(driver.step==3 && settle() && desktop.path==source && desktop.version==version &&
                      desktop.draft(h)==draft && desktop.staged==1 && localView.worktrees==trees &&
                      !std::filesystem::exists(parent/(tracking?"notes-dual":"notes-origin-dual")) &&
                      !std::filesystem::exists(parent/"cancel-tree"),__LINE__);
    }
    desktop.restoreDraft(h,original);
    repoLibrary=std::move(saved);
    std::cout<<"PASS branch picker to worktree: same-name local and remote tips, directory edits and cancellation"<<std::endl;
}
