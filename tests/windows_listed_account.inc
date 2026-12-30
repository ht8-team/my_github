// Select a different repository through the filtered native picker. The
// account dialog must never borrow the active checkout's author or branches.
struct ListedAccountDriver {
    enum Mode {Missing,Cancel,Stale,Replaced,Open,Create,Return} mode;
    std::string folder;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Listed account failed at "<<line<<std::endl;std::exit(495);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto s=reinterpret_cast<ListedAccountDriver*>(GetPropW(owner,L"ListedAccount"));
        if(!s)return;
        check(GetTickCount64()<s->deadline,__LINE__);
        auto h=pickerTestPopup(owner);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(!s->step && GetDlgItem(h,PICKER_LIST)) {
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
            set(h,QUERY,wide(s->folder));
            auto i=picker->selectedRow(h);
            check(size_t(i)<picker->entries.size() && picker->entries[i]==wide(s->folder) && i!=picker->current,__LINE__);
            ++s->step;
            if(s->mode==Cancel || s->mode==Open) {
                BYTE saved[256]{},keys[256]{};
                keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
                check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
                auto field=s->mode==Cancel?QUERY:PICKER_LIST;
                check(send(h,field,WM_GETDLGCODE,'K')&DLGC_WANTMESSAGE,__LINE__);
                send(h,field,WM_KEYDOWN,'K');
                check(SetKeyboardState(saved),__LINE__);
            } else if(s->mode==Create || s->mode==Return || s->mode==Replaced) {
                auto target=profileFromMenu(s->folder,1-selected,false);
                auto stale=target;stale.folder=desktop.path;
                picker->chooseProfile(h,stale);
                check(!picker->preferredProfile && picker->choice==-1,__LINE__);
                picker->chooseProfile(h,target);
            } else SendMessageW(h,WM_COMMAND,REPO_ACCOUNT,0);
            return;
        }
        if(s->step==2 && GetDlgItem(h,TREE_BRANCHES)) {
            auto form=reinterpret_cast<WorktreeForm*>(GetWindowLongPtrW(h,DWLP_USER));
            if(form->pending || form->task.valid() || form->writing)return;
            check(form->listed && form->folder==s->folder && form->destination && form->destination->to=="102" &&
                form->request.contains("plan") && form->request.at("protectWorkspace")==desktop.path &&
                form->version.at("branch")=="main" && text(h,NEW_BRANCH)==L"workspace-2" &&
                text(h,REPO_NAME)==L"notes-workspace-2" && IsWindowEnabled(GetDlgItem(h,IDOK)) &&
                snapshot(h,L"listed-account-tree"),__LINE__);
            ++s->step;send(h,IDOK,BM_CLICK);return;
        }
        if(s->step!=1 || !GetDlgItem(h,REPO_ACCOUNT_PATH))return;
        using Form=RepositoryAccountPicker;
        auto picker=reinterpret_cast<Form*>(GetWindowLongPtrW(h,DWLP_USER));
        if(picker->task.valid()) {
            check(!IsWindowEnabled(GetDlgItem(h,IDOK)) && text(h,IDENTITY_PREVIEW).empty(),__LINE__);return;
        }
        ++s->step;
        check(picker->listed && picker->folder==s->folder && text(h,REPO_LOCATION)==wide(s->folder),__LINE__);
        if(s->mode==Create || s->mode==Return || s->mode==Replaced) {
            check(picker->choice==1-selected && picker->owner==profileId(1-selected) && text(h,QUERY).empty() &&
                text(h,REPO_ACCOUNT_ROUTE).find(profileTitle(1-selected))!=std::wstring::npos,__LINE__);
            if(s->mode==Create)check(snapshot(h,L"listed-account-menu"),__LINE__);
        } else {
            set(h,QUERY,L"cloud-demo");
            set(h,QUERY,L"");
        }
        if(s->mode==Missing) {
            check(!picker->ready() && !IsWindowEnabled(GetDlgItem(h,IDOK)) && text(h,IDENTITY_PREVIEW).empty() &&
                  text(h,IDCANCEL)==L"关闭",__LINE__);
            send(h,IDCANCEL,BM_CLICK);return;
        }
        check(picker->ready() && picker->choice==1-selected && IsWindowEnabled(GetDlgItem(h,IDOK)) &&
            text(h,REPO_ACCOUNT_PATH)==L"共用所选目录",__LINE__);
        if(s->mode==Return) {
            auto trees=picker->registered();
            check(trees.size()==1 && trees.front().at("identity").at("branch")=="workspace-2",__LINE__);
            picker->destination(h,Form::Location::Existing,trees.front());
        } else {
            check(text(h,HEADING)==L"设计笔记    ·    main" && picker->canCreate() &&
                text(h,IDENTITY_PREVIEW).find(L"Updated Author <notes@example.invalid>")!=std::wstring::npos &&
                picker->source.at("origin").at("repo")=="design/next",__LINE__);
            if(s->mode==Cancel)check(snapshot(h,L"listed-account"),__LINE__);
            if(s->mode==Stale)picker->source["email"]="changed@example.invalid";
            if(s->mode==Replaced)picker->source["checkoutReference"]["admin"]=Json::array();
            if(s->mode==Create)picker->destination(h,Form::Location::Create);
        }
        send(h,s->mode==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
void listedAccountWindows(HWND h,bool night,const auto& settle) {
    using Driver=ListedAccountDriver;
    auto check=Driver::check;
    auto parent=std::filesystem::absolute(night?"listed-dark":"listed-light");
    auto notes=utfPath(parent/"notes"),missing=utfPath(parent/"missing");
    auto atlas=utfPath(std::filesystem::absolute(night?"projects-dark/atlas":"projects-light/atlas"));
    auto active=desktop.path;
    auto version=desktop.version;
    auto draft=desktop.draft(h);
    auto count=jobs.size();
    check(selected==0 && active!=notes && desktop.version.at("branch")=="workspace-2",__LINE__);
    repoLibrary=repositories::Library::update(recentFolder(),"101",[&](auto& list){
        list.remember(notes,{{"repo","design/next"}});list.aliases[notes]="设计笔记";
        list.remember(active,desktop.origin);
    });
    auto original=repoLibrary;
    auto other=repositories::Library::read(recentFolder(),"102");
    check(!other.contains(notes) && other.contains(atlas),__LINE__);
    auto run=[&](Driver::Mode mode,const std::string& folder) {
        Driver driver{mode,folder};
        check(SetPropW(h,L"ListedAccount",&driver) && SetTimer(h,245,40,Driver::tick),__LINE__);
        pickLocal(h,REPOSITORY);
        KillTimer(h,245);RemovePropW(h,L"ListedAccount");
        check(driver.step==(mode==Driver::Create?3:2) && settle() && jobs.size()==count && localMode && !fetching.job,__LINE__);
    };
    // A path can disappear even with the optional status indicators off.
    repoLibrary.remember(missing,Json::object());
    auto automatic=std::exchange(preferences.repositoryIndicators,false);
    run(Driver::Missing,missing);
    preferences.repositoryIndicators=automatic;repoLibrary=original;
    for(auto mode:{Driver::Cancel,Driver::Stale,Driver::Replaced}) {
        run(mode,notes);
        check(selected==0 && desktop.version==version && desktop.path==active && desktop.draft(h)==draft &&
            repoLibrary==original && repositories::Library::read(recentFolder(),"102")==other,__LINE__);
    }
    for(auto mode:{Driver::Open,Driver::Create}) {
        run(mode,notes);
        auto target=mode==Driver::Open?notes:utfPath(parent/"notes-workspace-2");
        check(selected==1 && desktop.path==target && repoLibrary.recent.front()==target &&
            desktop.gitAuthor=="Updated Author" && text(h,LOCAL_SUMMARY).empty() && !repoLibrary.aliases.contains(target) &&
            desktop.version.at("branch")== (mode==Driver::Open?"main":"workspace-2") &&
            repositories::Library::read(recentFolder(),"101")==original,__LINE__);
        set(h,LOCAL_SUMMARY,L"另一账号的笔记");
        run(Driver::Return,atlas);
        check(selected==0 && desktop.path==active && desktop.version==version && desktop.draft(h)==draft &&
            repoLibrary.aliases.at(notes)=="设计笔记" && vault::initialAccount(accounts,sessionFolder())==0,__LINE__);
    }
    std::cout<<"PASS listed account search, keyboard, missing checkout, stale preview, shared directory, new and registered worktrees and isolated drafts"<<std::endl;
}
