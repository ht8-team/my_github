// Drive both modal dialogs against a dirty checkout. Git independently
// inspects the index and the files after the window exits.
struct AccountWorktreeDriver {
    enum Action { Cancel,Create,Return,Resume } action;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Account worktree check failed at "<<line<<std::endl;std::exit(421);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<AccountWorktreeDriver*>(GetPropW(owner,L"AccountWorktreeDriver"));
        if(!self)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(self->step==0 && GetDlgItem(h,REPO_ACCOUNT_PATH)) {
            using Picker=RepositoryAccountPicker;
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
            require(picker && !IsWindowEnabled(GetDlgItem(h,REPO_ACCOUNT_PATH)),__LINE__);
            set(h,QUERY,self->action==Return?L"cloud-demo":L"lin-demo");
            require(picker->choice==1-selected && IsWindowEnabled(GetDlgItem(h,REPO_ACCOUNT_PATH)),__LINE__);
            auto trees=picker->registered();
            auto menu=picker->folderMenu(trees);
            require(GetMenuItemID(menu,1)==2 && !(GetMenuState(menu,1,MF_BYPOSITION)&MF_GRAYED),__LINE__);
            if(self->action==Cancel || self->action==Create) {
                require(trees.empty() && GetMenuItemCount(menu)==2,__LINE__);
                picker->destination(h,Picker::Location::Create);
                require(text(h,IDOK)==L"下一步" && snapshot(h,L"repo-account-new-tree"),__LINE__);
                set(h,QUERY,L"本地档案");
                require(picker->location==Picker::Location::Current && text(h,IDOK)==L"切换并打开",__LINE__);
                set(h,QUERY,L"lin-demo");
                picker->destination(h,Picker::Location::Create);
            } else {
                require(trees.size()==1 && GetMenuItemID(menu,3)==3,__LINE__);
                picker->destination(h,Picker::Location::Existing,trees.front());
                require(text(h,REPO_LOCATION)==wide(trees.front().value("path","")),__LINE__);
                if(self->action==Resume)require(snapshot(h,L"repo-account-resume"),__LINE__);
            }
            DestroyMenu(menu);++self->step;send(h,IDOK,BM_CLICK);return;
        }
        if(self->step!=1 || !GetDlgItem(h,TREE_BRANCHES))return;
        auto form=reinterpret_cast<WorktreeForm*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->pending || form->task.valid())return;
        require(form->destination && form->destination->to=="101" && form->request.value("separate",false) &&
            form->request.contains("plan") && text(h,NEW_BRANCH)==L"workspace-2" &&
            text(h,REPO_NAME)==L"atlas-workspace-2" && text(h,REPO_GUIDE).find(L"SOCKS5")!=std::wstring::npos &&
            IsWindowEnabled(GetDlgItem(h,IDOK)) && snapshot(h,L"repo-account-create"),__LINE__);
        ++self->step;send(h,self->action==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
void accountWorktreeWindows(HWND h,bool night,const auto& settle) {
    using Driver=AccountWorktreeDriver;
    auto check=Driver::require;
    auto parent=std::filesystem::absolute(night?L"projects-dark":L"projects-light");
    auto source=utfPath(parent/L"atlas");
    auto count=jobs.size();
    desktop.open(h,source);
    check(settle() && selected==1 && desktop.path==source && desktop.staged==1 && rows.size()==3,__LINE__);
    // Regular fixture opens use an in-memory library. Seed the real, temporary
    // DPAPI record so the return leg can only pick the registered source.
    repositories::Library::update(recentFolder(),"102",[&](auto& list){
        list.remember(source,Json::object());list.aliases[source]="工作笔记";
    });
    auto before=desktop.version;
    set(h,LOCAL_SUMMARY,L"原目录草稿");
    auto run=[&](Driver::Action action) {
        Driver driver{action};
        check(SetPropW(h,L"AccountWorktreeDriver",&driver) && SetTimer(h,186,40,Driver::tick),__LINE__);
        menuCommand(h,REPO_ACCOUNT);
        KillTimer(h,186);RemovePropW(h,L"AccountWorktreeDriver");
        check(driver.step==(action==Driver::Create || action==Driver::Cancel?2:1) && settle() && jobs.size()==count,__LINE__);
    };
    run(Driver::Cancel);
    check(selected==1 && desktop.version==before && !std::filesystem::exists(parent/L"atlas-workspace-2") &&
        text(h,LOCAL_SUMMARY)==L"原目录草稿",__LINE__);
    run(Driver::Create);
    auto linked=desktop.path;
    check(selected==0 && std::filesystem::equivalent(wide(linked),parent/L"atlas-workspace-2") &&
        desktop.version.at("branch")=="workspace-2" && desktop.version.at("head")==before.at("head") &&
        !desktop.staged && rows.empty() && text(h,LOCAL_SUMMARY).empty() && !repoLibrary.contains(source) &&
        repoLibrary.recent.front()==linked && !repoLibrary.aliases.contains(linked) &&
        !repositories::Library::read(recentFolder(),"102").contains(linked),__LINE__);
    set(h,LOCAL_SUMMARY,L"独立草稿");
    auto stale=localView.worktrees.front();
    stale["identity"]["head"]="stale";
    desktop.switchTree(h,stale,false,desktop.treeAccount(1,false));
    check(settle() && selected==0 && desktop.path==linked && text(h,LOCAL_SUMMARY)==L"独立草稿" &&
        text(h,STATUS).find(L"已变化")!=std::wstring::npos,__LINE__);
    run(Driver::Return);
    check(selected==1 && desktop.path==source && desktop.version==before && desktop.staged==1 && rows.size()==3 &&
        text(h,LOCAL_SUMMARY)==L"原目录草稿" && text(h,REPOSITORY)==L"工作笔记",__LINE__);
    run(Driver::Resume);
    check(selected==0 && desktop.path==linked && rows.empty() && text(h,LOCAL_SUMMARY)==L"独立草稿" &&
        vault::initialAccount(accounts,sessionFolder())==0,__LINE__);
    std::cout<<"PASS account worktree creation, cancellation, stale target, registered return and isolated drafts"<<std::endl;
}
