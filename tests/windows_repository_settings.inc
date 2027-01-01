struct RepositorySettingsDriver {
    enum Mode {Cancel,Inherit,Save,Profile,Rules,Link,Replace,CancelLink,Discover,ChooseParent,ResetTarget} mode;
    int stage=0;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Repository settings check failed at "<<line<<std::endl;std::exit(368);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto s=reinterpret_cast<RepositorySettingsDriver*>(GetPropW(owner,L"RepositorySettingsDriver"));
        if(!s)return;
        check(GetTickCount64()<s->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(GetDlgItem(h,COMMIT_GIT_OPTIONS)) {
            if(!s->stage){s->stage=1;send(h,REPOSITORY_SETTINGS,BM_CLICK);}
            return;
        }
        if(!GetDlgItem(h,IDENTITY_LOCAL))return;
        auto form=reinterpret_cast<RepositorySettings*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->task.valid())return;
        auto navigate=[&](int page) {
            send(h,OPT_NAV,LB_SETCURSEL,page);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(OPT_NAV,LBN_SELCHANGE),(LPARAM)GetDlgItem(h,OPT_NAV));
            check(form->active==page && bool(IsWindowVisible(GetDlgItem(h,RULES_EDITOR)))==(page==1) &&
                  bool(IsWindowVisible(GetDlgItem(h,AUTHOR_EMAIL)))==(page==2),__LINE__);
        };
        if(s->mode==Discover || s->mode==ChooseParent || s->mode==ResetTarget) {
            if(s->stage!=0) {
                std::cerr<<"Fork settings: "<<toUtf8(text(h,INFO))<<std::endl;check(false,__LINE__);
            }
            auto active=[&](int id){return IsWindowEnabled(GetDlgItem(h,id))!=FALSE;};
            check(send(h,OPT_NAV,LB_GETCOUNT)==4 && !form->fork.lookup.valid(),__LINE__);
            navigate(3);
            check(IsWindowVisible(GetDlgItem(h,FORK_CHECK)) && active(FORK_CHECK) && !active(IDOK),__LINE__);
            if(s->mode==ResetTarget) {
                check(IsDlgButtonChecked(h,FORK_PARENT) && form->fork.saved.is_object(),__LINE__);
                send(h,FORK_SELF,BM_CLICK);
                check(active(IDOK) && !form->fork.lookup.valid() && snapshot(h,L"fork-self"),__LINE__);
            } else {
                check(!active(FORK_PARENT) && IsDlgButtonChecked(h,FORK_SELF),__LINE__);
                auto inspect=[&](Json result) {
                    send(h,FORK_CHECK,BM_CLICK);
                    check(form->fork.lookup.valid() && !active(IDOK) && !active(FORK_CHECK),__LINE__);
                    form->fork.simulated.set_value(std::move(result));SendMessageW(h,WM_TIMER,1,0);
                    check(!form->fork.lookup.valid() && active(FORK_CHECK),__LINE__);
                };
                inspect({{"ok",false},{"error","网络中断"}});
                check(!active(FORK_PARENT) && text(h,FORK_STATUS)==L"网络中断",__LINE__);
                inspect({{"ok",true},{"parent",nullptr}});
                check(!active(FORK_PARENT) && !active(IDOK) && snapshot(h,L"fork-independent"),__LINE__);
                auto target=mygh::forkParent("studio/notes",{{"id",101},{"full_name","studio/notes"},{"fork",true},
                    {"parent",{{"id",202},{"full_name","team/desktop-notes"},{"default_branch","release/stable"}}}});
                inspect({{"ok",true},{"parent",target}});
                check(active(FORK_PARENT) && !active(IDOK),__LINE__);
                send(h,FORK_PARENT,BM_CLICK);navigate(1);navigate(3);
                check(active(IDOK) && form->fork.draft==target && snapshot(h,L"fork-parent"),__LINE__);
            }
            s->stage=2;send(h,s->mode==Discover?IDCANCEL:IDOK,BM_CLICK);return;
        }
        if(s->mode==Link || s->mode==Replace || s->mode==CancelLink) {
            if(s->stage!=0 || !form->origin.is_object()) {
                std::cerr<<"Origin settings: "<<toUtf8(text(h,INFO))<<std::endl;check(false,__LINE__);
            }
            bool replacing=s->mode==Replace;
            check(form->active==RepositorySettings::Remote && !IsWindowEnabled(GetDlgItem(h,IDOK)) &&
                  bool(IsWindowVisible(GetDlgItem(h,ORIGIN_PUBLISH)))==!replacing,__LINE__);
            if(!replacing)check(snapshot(h,L"repository-settings-no-remote"),__LINE__);
            else check(form->originalRepo=="studio/notes" && form->origin.at("count")==4,__LINE__);
            set(h,ORIGIN_URL,L"https://example.invalid/studio/repo");
            check(!IsWindowEnabled(GetDlgItem(h,IDOK)) && !IsWindowVisible(GetDlgItem(h,ORIGIN_CONFIRM)),__LINE__);
            set(h,ORIGIN_URL,L"studio/draft");send(h,ORIGIN_CONFIRM,BM_CLICK);
            check(IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            set(h,ORIGIN_URL,replacing?L"https://github.com/team/desktop-notes.git":L"studio/notes");
            check(!IsWindowEnabled(GetDlgItem(h,IDOK)) && !IsDlgButtonChecked(h,ORIGIN_CONFIRM),__LINE__);
            navigate(2);navigate(0);
            send(h,ORIGIN_CONFIRM,BM_CLICK);
            check(IsWindowEnabled(GetDlgItem(h,IDOK)) &&
                snapshot(h,replacing?L"repository-settings-remote":L"repository-settings-link"),__LINE__);
            s->stage=2;send(h,s->mode==CancelLink?IDCANCEL:IDOK,BM_CLICK);return;
        }
        if(s->mode!=Cancel && !s->stage)navigate(2);
        if(s->mode==Rules) {
            auto lock=desktop.path+"/.git/config.lock";
            if(s->stage==1) {
                check(form->rulesSaved && !form->identitySaved && form->active==RepositorySettings::Identity &&
                      text(h,INFO).find(L"忽略文件已保存")!=std::wstring::npos && text(h,AUTHOR_NAME)==L"Lin Chen" &&
                      !form->rulesDirty && form->identityDirty && std::filesystem::remove(lock),__LINE__);
                check(snapshot(h,L"repository-settings-retry"),__LINE__);
                s->stage=2;send(h,IDOK,BM_CLICK);return;
            }
            check(s->stage==0 && form->canEdit() && form->rules.value("staged",false),__LINE__);
            set(h,AUTHOR_NAME,L"Lin Chen");navigate(1);
            check(text(h,RULES_EDITOR)==L"# 保留工作区备注\r\n*.tmp\r\n",__LINE__);
            auto scrollbars=[&]{return GetWindowLongPtrW(GetDlgItem(h,RULES_EDITOR),GWL_STYLE)&(WS_HSCROLL|WS_VSCROLL);};
            auto editRules=[&](const std::wstring& content) {
                send(h,RULES_EDITOR,EM_SETSEL,0,-1);
                send(h,RULES_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)content.c_str());
            };
            check(!scrollbars(),__LINE__);
            auto longRule=std::wstring(180,L'x')+L"*.cache";
            editRules(longRule);
            check(!scrollbars() && send(h,RULES_EDITOR,EM_GETLINECOUNT)>1 && text(h,RULES_EDITOR)==longRule,__LINE__);
            std::wstring many;
            for(int i=0;i<36;++i)many+=L"/cache/"+std::to_wstring(i)+L"\r\n";
            editRules(many);send(h,RULES_EDITOR,EM_LINESCROLL,0,24);
            check(scrollbars()==WS_VSCROLL && send(h,RULES_EDITOR,EM_GETFIRSTVISIBLELINE)>0 &&
                snapshot(h,L"repository-settings-scroll"),__LINE__);
            auto lines=L"# 保留工作区备注\r\n/build/\r\n\r\n# 保留示例日志\r\n*.log\r\n!example.log\r\n";
            editRules(lines);navigate(2);navigate(1);
            check(!scrollbars() && text(h,RULES_EDITOR)==lines && form->rulesDirty && form->identityDirty &&
                  IsWindowEnabled(GetDlgItem(h,IDOK)) && snapshot(h,L"repository-settings-ignore"),__LINE__);
            std::ofstream(lock)<<"busy";
            s->stage=1;send(h,IDOK,BM_CLICK);return;
        }
        if(s->stage==2 || !form->review.is_object()) {
            std::cerr<<"Settings status: "<<toUtf8(text(h,INFO))<<std::endl;check(false,__LINE__);
        }
        s->stage=2;
        auto active=[&](int id){return IsWindowEnabled(GetDlgItem(h,id))!=FALSE;};
        check(!active(IDOK) && form->custom==(s->mode!=Save) &&
              LOWORD(SendMessageW(h,DM_GETDEFID,0,0))==IDOK,__LINE__);
        if(s->mode==Profile) {
            check(text(h,AUTHOR_NAME)==L"林晨" && text(h,IDENTITY_PREVIEW).find(L"Taylor")!=std::wstring::npos &&
                  snapshot(h,L"repository-settings-profile"),__LINE__);
            send(h,IDCANCEL,BM_CLICK);return;
        }
        if(s->mode==Inherit) {
            send(h,IDENTITY_INHERIT,BM_CLICK);
            check(active(IDOK) && !active(AUTHOR_NAME) && !active(AUTHOR_EMAIL) &&
                  snapshot(h,L"repository-settings-inherit"),__LINE__);
            send(h,IDOK,BM_CLICK);return;
        }
        if(s->mode==Save)send(h,IDENTITY_LOCAL,BM_CLICK);
        check(active(AUTHOR_NAME) && active(AUTHOR_EMAIL),__LINE__);
        set(h,AUTHOR_NAME,L"林晨");set(h,AUTHOR_EMAIL,L"bad@@example.invalid");
        check(!active(IDOK),__LINE__);
        set(h,AUTHOR_EMAIL,L"lin@example.invalid");
        send(h,IDENTITY_INHERIT,BM_CLICK);send(h,IDENTITY_LOCAL,BM_CLICK);
        check(active(IDOK) && text(h,AUTHOR_NAME)==L"林晨" && text(h,AUTHOR_EMAIL)==L"lin@example.invalid" &&
              text(h,IDENTITY_PREVIEW).find(L"林晨")!=std::wstring::npos,__LINE__);
        if(s->mode==Save)check(snapshot(h,L"repository-settings"),__LINE__);
        if(s->mode==Save || s->mode==Cancel) {
            navigate(1);
            check(form->canEdit() && !form->rules.value("exists",true) && text(h,RULES_EDITOR).empty(),__LINE__);
            auto content=L"# "+std::wstring(150,L'0')+L"\r\n# 临时文件\r\n*.tmp\r\n";
            send(h,RULES_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)content.c_str());
            check(send(h,RULES_EDITOR,EM_GETLINECOUNT)>4 && text(h,RULES_EDITOR)==content,__LINE__);
            navigate(2);
            check(form->rulesDirty && text(h,AUTHOR_NAME)==L"林晨",__LINE__);
        }
        send(h,s->mode==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};

bool repositorySettingsWindows(HWND h,bool night,const auto& settle) {
    using Driver=RepositorySettingsDriver;
    auto fail=[](int line){std::cerr<<"Repository settings flow failed at "<<line<<std::endl;return false;};
    desktop.open(h,night?"identity-dark":"identity-light");
    if(!settle() || localLog || desktop.author!="Original" || gitSettings().custom())return fail(__LINE__);
    auto menu=menuEntries(h,MENU_REPO);
    if(std::none_of(menu.begin(),menu.end(),[](const auto& item){
        return item.command==REPOSITORY_SETTINGS && item.enabled;
    }))return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"保留此草稿");
    auto draft=desktop.draft(h);
    auto run=[&](Driver::Mode mode) {
        Driver driver{mode};
        if(!SetPropW(h,L"RepositorySettingsDriver",&driver) || !SetTimer(h,107,40,Driver::tick))return false;
        if(mode==Driver::Cancel)send(h,COMMIT_IDENTITY,BM_CLICK);
        else menuCommand(h,REPOSITORY_SETTINGS);
        KillTimer(h,107);RemovePropW(h,L"RepositorySettingsDriver");
        return driver.stage==2 && settle() && desktop.draft(h)==draft;
    };
    if(!run(Driver::Cancel) || desktop.author!="Original" || std::filesystem::exists(desktop.path+"/.gitignore"))return fail(__LINE__);
    if(!run(Driver::Inherit) || !run(Driver::Save) || desktop.author!="林晨" ||
        desktop.email!="lin@example.invalid" || localView.author!=L"林晨")return fail(__LINE__);
    if(rows.size()!=2 || localView.choices.at(".gitignore") || !localView.choices.at("draft.md"))return fail(__LINE__);
    auto saved=preferences;
    preferences.update(settingsOwner(),{"main","Taylor","taylor@example.invalid"});desktop.applyIdentity(h);
    if(!run(Driver::Profile) || desktop.author!="Taylor" || desktop.gitAuthor!="林晨")return fail(__LINE__);
    preferences=saved;desktop.applyIdentity(h);
    set(h,LOCAL_SUMMARY,L"");
    desktop.open(h,night?"rules-dark":"rules-light");
    if(!settle() || desktop.author!="Original" || desktop.staged!=1 || !localView.choices.at(".gitignore"))return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"保留暂存版本");draft=desktop.draft(h);
    auto version=desktop.version;
    if(!run(Driver::Rules) || desktop.author!="Lin Chen" || desktop.version!=version ||
       !localView.choices.at(".gitignore") || desktop.staged!=1 || rows.size()!=4)return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"");
    desktop.open(h,night?"link-dark":"link-light");
    if(!settle() || desktop.syncAction()!=PUBLISH_REPO)return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"关联已有仓库");draft=desktop.draft(h);
    if(!run(Driver::CancelLink) || desktop.syncAction()!=PUBLISH_REPO || !run(Driver::Link) ||
       desktop.syncAction()!=GIT_FETCH || repoLibrary.origins.at(desktop.path)!="studio/notes")return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"");
    desktop.open(h,night?"origin-dark":"origin-light");
    if(!settle() || desktop.trackingNames.size()!=2 || desktop.origin.value("repo","")!="studio/notes")return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"保留远程变更前的草稿");draft=desktop.draft(h);
    repoLibrary.aliases[desktop.path]="研发笔记";
    auto previousOrigin=desktop.origin;
    if(!run(Driver::Discover) || desktop.forkParent().is_object() || !run(Driver::ChooseParent) ||
       desktop.origin!=previousOrigin || desktop.contributionRepo()!="team/desktop-notes" ||
       repositoryRemote(desktop.path)!="studio/notes" || desktop.syncAction()!=GIT_FETCH ||
       repositoryWebUrl(desktop.path,LIB_WEB)!="https://github.com/team/desktop-notes" ||
       repositoryWebUrl(desktop.path,FORK_ISSUE)!="https://github.com/team/desktop-notes/issues/new/choose" ||
       pullCompareUrl()!="https://github.com/studio/notes/pull/new/team:desktop-notes:release%2Fstable...studio:notes:main")return fail(__LINE__);
    {
        BranchStart start("feature/notes");
        auto create=CreateDialogParamW(app,MAKEINTRESOURCEW(BRANCH_BASE_DIALOG),h,branchStartProc,(LPARAM)&start);
        if(!create || !start.needsFetch() || start.choices.front().base.at("name")!="release/stable" ||
           text(create,IDOK)!=L"抓取上游…" || text(create,INFO).find(L"\r\n")==std::wstring::npos ||
           !snapshot(create,L"branch-upstream"))return fail(__LINE__);
        // An exact local name outranks the upstream suffix. Completing the
        // simulated fetch must keep the manually selected upstream row.
        set(create,QUERY,L"stable");
        if(send(create,PICK_START,LB_GETCOUNT)!=2 || start.index<=0 ||
           start.choices.at(start.index).title!=L"stable")return fail(__LINE__);
        auto sha=desktop.version.value("head","");
        start.receivedParent(create,0,sha);
        if(!start.choices.front().sha.empty() || start.index==0)return fail(__LINE__);
        send(create,PICK_START,LB_SETCURSEL,1);
        SendMessageW(create,WM_COMMAND,MAKEWPARAM(PICK_START,LBN_SELCHANGE),LPARAM(GetDlgItem(create,PICK_START)));
        if(start.index!=0 || !start.needsFetch())return fail(__LINE__);
        start.receivedParent(create,0,sha);
        if(start.index!=0 || start.needsFetch() || send(create,PICK_START,LB_GETCURSEL)!=1 ||
           start.choices.front().base.at("tip")!=sha || start.choices.front().sha!=wide(sha) ||
           text(create,IDOK)!=L"创建并切换" || !IsWindowEnabled(GetDlgItem(create,IDOK)) ||
           text(create,QUERY)!=L"stable" || text(create,NEW_BRANCH)!=L"feature/notes" ||
           !snapshot(create,L"branch-start-upstream-selected"))return fail(__LINE__);
        DestroyWindow(create);
        Picker picker{BRANCH_PICK,{L"main"},0};
        auto popup=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker);
        if(!popup || picker.repo!="team/desktop-notes" || !picker.tabs())return fail(__LINE__);
        send(popup,PICKER_PULLS,BM_CLICK);
        if(!picker.pullTask.valid())return fail(__LINE__);
        picker.simulated.set_value(PullDriver::page(42,4));SendMessageW(popup,WM_TIMER,2,0);
        if(picker.checks.task.valid()) {
            picker.checks.simulated.set_value(PullDriver::outcomes(picker.checks));SendMessageW(popup,WM_TIMER,3,0);
        }
        if(picker.pulls.size()!=4 || text(popup,PICKER_PULLS).find(L"上游")==std::wstring::npos ||
           !snapshot(popup,L"fork-pulls"))return fail(__LINE__);
        DestroyWindow(popup);
        PullReview form{picker.pulls.front().data,picker.repo,{},picker.accountId,L"测试账号",&picker.checks};
        auto detail=CreateDialogParamW(app,MAKEINTRESOURCEW(PULL_DIALOG),h,pullProc,(LPARAM)&form);
        if(!detail || form.url()!="https://github.com/team/desktop-notes/pull/42" ||
           text(detail,NEW_BRANCH)!=L"upstream-pr-42" || !snapshot(detail,L"fork-detail"))return fail(__LINE__);
        DestroyWindow(detail);
    }
    if(!run(Driver::ResetTarget) || desktop.contributionRepo()!="studio/notes" ||
       !pullCompareUrl().empty() || !run(Driver::ChooseParent))return fail(__LINE__);
    if(!run(Driver::Replace) || desktop.forkParent().is_object() || repoLibrary.parents.contains(desktop.path) || desktop.syncAction()!=GIT_FETCH || !desktop.trackingNames.empty() ||
        desktop.origin!=Json{{"repo","team/desktop-notes"}} || repoLibrary.origins.at(desktop.path)!="team/desktop-notes" ||
        repoLibrary.aliases.at(desktop.path)!="研发笔记")return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"");
    return true;
}
