// Exercise the filtered list command and a separate native modal. Neither
// successful nor failed edits should cause a checkout or a change of profile.
struct ListedSettingsDriver {
    enum Mode {Missing,Stale,Cancel,Save,Replace,Shared} mode;
    std::string path;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Listed settings failed at "<<line<<std::endl;std::exit(483);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto s=reinterpret_cast<ListedSettingsDriver*>(GetPropW(owner,L"ListedSettings"));
        if(!s)return;
        check(GetTickCount64()<s->deadline,__LINE__);
        auto h=pickerTestPopup(owner);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(!s->step && GetDlgItem(h,PICKER_LIST)) {
            set(h,QUERY,wide(s->path));
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
            int i=picker->selectedRow(h);
            check(size_t(i)<picker->entries.size() && picker->entries[i]==wide(s->path),__LINE__);
            ++s->step;SendMessageW(h,WM_COMMAND,REPOSITORY_SETTINGS,0);return;
        }
        if(!GetDlgItem(h,ORIGIN_URL))return;
        auto form=reinterpret_cast<RepositorySettings*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->task.valid())return;
        if(s->step!=1 || (s->mode!=Missing && !form->origin.is_object()))
            std::cerr<<"Listed mode "<<s->mode<<": "<<toUtf8(text(h,INFO))<<std::endl;
        check(s->step==1 && !form->current && form->path==s->path && text(h,OPT_ABOUT)==wide(s->path),__LINE__);
        ++s->step;
        auto ready=[&](int id){return IsWindowEnabled(GetDlgItem(h,id))!=FALSE;};
        check(!ready(IDOK) && !IsWindowVisible(GetDlgItem(h,ORIGIN_PUBLISH)),__LINE__);
        if(s->mode==Missing) {
            check(!ready(OPT_NAV) && !form->checkout.is_object() && text(h,IDCANCEL)==L"关闭",__LINE__);
            send(h,IDCANCEL,BM_CLICK);return;
        }
        check(form->checkout.value("path","")==s->path && form->canEdit() && form->origin.is_object(),__LINE__);
        // A multiline Win32 edit sends no EN_CHANGE on WM_SETTEXT. Use the
        // same replacement path as a paste and check the button before leaving the page.
        auto editRules=[&](const wchar_t* lines) {
            form->page(h,RepositorySettings::Ignore);
            check(text(h,RULES_EDITOR).empty() && ready(RULES_EDITOR),__LINE__);
            send(h,RULES_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)lines);
            check(form->rulesDirty && ready(IDOK),__LINE__);
        };
        if(s->mode==Shared) {
            check(form->sharedConfig && (GetWindowLongPtrW(GetDlgItem(h,ORIGIN_URL),GWL_STYLE)&ES_READONLY) &&
                !ready(IDENTITY_LOCAL) && !ready(AUTHOR_NAME) && snapshot(h,L"repository-settings-shared"),__LINE__);
            editRules(L"*.tmp\r\n");
        } else {
            check(!form->sharedConfig && form->fork.source=="design/notes" &&
                send(h,OPT_NAV,LB_GETCOUNT)==4 && IsWindowVisible(GetDlgItem(h,ORIGIN_AUTO_FETCH)),__LINE__);
            if(s->mode==Replace) {
                check(IsDlgButtonChecked(h,ORIGIN_AUTO_FETCH) && text(h,AUTHOR_NAME)==L"Updated Author" &&
                    text(h,RULES_EDITOR)==L"*.sketch\r\n",__LINE__);
                set(h,ORIGIN_URL,L"design/next");
                check(!ready(IDOK),__LINE__);
                send(h,ORIGIN_CONFIRM,BM_CLICK);
            } else {
                send(h,ORIGIN_AUTO_FETCH,BM_CLICK);
                editRules(L"*.sketch\r\n");
                form->page(h,RepositorySettings::Identity);
                check(text(h,AUTHOR_NAME)==L"Notes Author",__LINE__);
                set(h,AUTHOR_NAME,L"Updated Author");
                check(ready(IDOK) && form->automaticDirty() && form->identityDirty && form->rulesDirty,__LINE__);
                if(s->mode==Stale) {
                    int prior=selected;
                    accounts.push_back({{"id","909"},{"login","other-demo"},{"mode","direct"}});
                    selected=int(accounts.size())-1;
                    send(h,IDOK,BM_CLICK);
                    selected=prior;accounts.pop_back();
                    check(!form->task.valid() && !ready(IDOK),__LINE__);
                    send(h,IDCANCEL,BM_CLICK);return;
                }
                if(s->mode==Cancel){send(h,IDCANCEL,BM_CLICK);return;}
                check(snapshot(h,L"repository-settings-listed"),__LINE__);
            }
        }
        check(ready(IDOK),__LINE__);send(h,IDOK,BM_CLICK);
    }
};
void listedSettingsWindows(HWND h,bool night) {
    using Driver=ListedSettingsDriver;
    auto check=Driver::check;
    auto original=repoLibrary;
    auto absolute=[](const std::string& name){return utfPath(std::filesystem::absolute(name));};
    auto path=absolute(night?"listed-dark/notes":"listed-light/notes");
    auto shared=absolute(night?"companion-dark":"companion-light");
    auto missing=absolute("missing-listed/notes");
    repoLibrary.remember(missing,Json::object());
    repoLibrary.remember(path,{{"repo","design/notes"}});
    repoLibrary.remember(shared,desktop.origin);
    repoLibrary.remember(desktop.path,desktop.origin);
    repoLibrary.aliases[path]="设计笔记";
    auto before=repoLibrary;
    auto menu=RepositoryMenu{desktop.path}.build(true);
    for(int id:{REPOSITORY_SETTINGS,WORKTREE_PICK,TREE_NEW})
        check(GetMenuState(menu,id,MF_BYCOMMAND)!=UINT(-1),__LINE__);
    auto profiles=GetSubMenu(menu,3);
    check(GetMenuState(profiles?profiles:menu,REPO_ACCOUNT,MF_BYCOMMAND)!=UINT(-1),__LINE__);
    DestroyMenu(menu);
    menu=RepositoryMenu{path}.build();
    check(GetMenuState(menu,REPOSITORY_SETTINGS,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(menu,TREE_NEW,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(menu,WORKTREE_PICK,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    DestroyMenu(menu);
    set(h,LOCAL_SUMMARY,L"保留原仓库草稿");
    auto draft=desktop.draft(h);
    auto root=desktop.path,author=desktop.gitAuthor,account=recentOwner();
    auto origin=desktop.origin,version=desktop.version;
    auto selection=send(h,ITEMS,LB_GETCURSEL);
    auto run=[&](Driver::Mode mode,const std::string& target) {
        Driver driver{mode,target};
        check(SetPropW(h,L"ListedSettings",&driver) && SetTimer(h,231,40,Driver::tick),__LINE__);
        pickLocal(h,REPOSITORY);
        KillTimer(h,231);RemovePropW(h,L"ListedSettings");
        check(driver.step==2 && localMode && !desktop.task.valid() && !fetching.job &&
            desktop.path==root && desktop.gitAuthor==author && desktop.origin==origin && desktop.version==version &&
            desktop.draft(h)==draft && recentOwner()==account && send(h,ITEMS,LB_GETCURSEL)==selection &&
            repoLibrary.paths==before.paths && repoLibrary.recent==before.recent && repoLibrary.aliases==before.aliases,__LINE__);
    };
    auto automatic=std::exchange(preferences.repositoryIndicators,false);
    run(Driver::Missing,missing);
    preferences.repositoryIndicators=automatic;
    run(Driver::Stale,path);
    run(Driver::Cancel,path);
    check(repoLibrary==before,__LINE__);
    run(Driver::Save,path);
    check(repoLibrary.fetchCheckouts.contains(path),__LINE__);
    auto wrong=repoLibrary.fetchCheckouts.at(path);
    wrong["admin"]=Json::array();
    check(!mygh::local(path,{{"op","repositoryIdentity"},{"settingsCheckout",wrong}}).value("ok",false),__LINE__);
    run(Driver::Replace,path);
    check(!repoLibrary.fetchCheckouts.contains(path) && repoLibrary.origins.at(path)=="design/next" &&
        repoLibrary.origins.at(root)==origin.value("repo",""),__LINE__);
    run(Driver::Shared,shared);
    set(h,LOCAL_SUMMARY,L"");repoLibrary=std::move(original);
    std::cout<<"PASS listed repository settings"<<std::endl;
}
