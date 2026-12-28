struct RepositorySettingsDriver {
    enum Mode {Cancel,Inherit,Save,Profile,Rules,Link,Replace,CancelLink} mode;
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
            check(scrollbars()==WS_VSCROLL && send(h,RULES_EDITOR,EM_GETFIRSTVISIBLELINE)>0,__LINE__);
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
    preferences.update(settingsOwner(),{"main","Taylor","taylor@example.invalid"});desktop.applyIdentity();
    if(!run(Driver::Profile) || desktop.author!="Taylor" || desktop.gitAuthor!="林晨")return fail(__LINE__);
    preferences=saved;desktop.applyIdentity();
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
    if(!run(Driver::Replace) || desktop.syncAction()!=GIT_FETCH || !desktop.trackingNames.empty() ||
        desktop.origin!=Json{{"repo","team/desktop-notes"}} || repoLibrary.origins.at(desktop.path)!="team/desktop-notes" ||
        repoLibrary.aliases.at(desktop.path)!="研发笔记")return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"");
    return true;
}
