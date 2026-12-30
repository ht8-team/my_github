#include "fork_settings.inc"
// Each page keeps its own draft. A read failure on one page leaves the others usable.
struct RepositorySettings {
    enum Page {Remote,Ignore,Identity,Fork};
    ForkSettings fork;
    bool forkSaved=false;
    Page active=Remote;
    static constexpr const wchar_t* names[]={L"远程仓库",L"忽略文件",L"Git 配置",L"Fork 目标"};
    static constexpr int icons[]={OPT_ACCOUNT,LOCAL_CHANGES,BRANCH_PICK,CLONE_FORK};
    const std::string path,workspace=localMode?desktop.path:"";
    const bool current=localMode && path==workspace;
    bool sharedConfig=false;
    explicit RepositorySettings(std::string folder):path(std::move(folder)) {
        if(current)fork.bind(path,desktop.origin.value("repo",""));
    }
    bool stillOpen() const {
        return profileIdAtOpen==recentOwner() && fork.account==settingsOwner() &&
            (localMode?desktop.path:"")==workspace && (current || repoLibrary.contains(path));
    }
    Json review,rules,origin;
    std::wstring originError;
    std::string originalRepo,target,savedRepo;
    bool originDirty=false,originAttempted=false;
    const std::string profileIdAtOpen=recentOwner();
    Json checkout=current?desktop.checkout:Json(nullptr);
    bool automaticBefore=false,automaticDraft=false,automaticSaved=false;
    bool supportsAutomatic() const {
        return !originalRepo.empty() && checkout.is_object() && checkout.value("path","")==path &&
            profileIdAtOpen==recentOwner() && (selected<0 || !accounts.at(selected).contains("sshRepo")) &&
            repoLibrary.origins.contains(path) && repoLibrary.origins.at(path)==originalRepo &&
            (!current || desktop.origin.value("repo","")==originalRepo);
    }
    bool automaticDirty() const {return !originDirty && automaticDraft!=automaticBefore;}
    CoAuthor draft,defaults,savedIdentity;
    std::wstring originalRules,identityError,rulesError;
    std::future<Json> task;
    bool custom=false,changing=false,saving=false;
    bool identityDirty=false,rulesDirty=false,rulesSaved=false,identitySaved=false;
    bool canEdit() const {return rules.is_object() && rules.value("editable",false);}
    void enable(HWND h,bool ready) {
        enabled(h,OPT_NAV,ready);
        if(!ready)for(int id:{FORK_SELF,FORK_PARENT,FORK_CHECK})enabled(h,id,false);
        for(int id:{IDENTITY_INHERIT,IDENTITY_LOCAL})enabled(h,id,ready && review.is_object() && !sharedConfig);
        for(int id:{AUTHOR_NAME,AUTHOR_EMAIL})enabled(h,id,ready && review.is_object() && custom && !sharedConfig);
        for(int id:{ORIGIN_URL,ORIGIN_CONFIRM,ORIGIN_PUBLISH,ORIGIN_AUTO_FETCH})enabled(h,id,ready && origin.is_object());
        send(h,ORIGIN_URL,EM_SETREADONLY,sharedConfig);
        enabled(h,RULES_EDITOR,ready && rules.is_object());
        send(h,RULES_EDITOR,EM_SETREADONLY,!canEdit());
        enabled(h,IDCANCEL,!saving);
        if(!ready)enabled(h,IDOK,false);
    }
    CoAuthor value(HWND h) const {
        return {trimCommitField(text(h,AUTHOR_NAME)),trimCommitField(text(h,AUTHOR_EMAIL))};
    }
    bool remoteValid(HWND h) {
        if(!origin.is_object()) {
            if(active==Remote)set(h,INFO,originError);
            return true;
        }
        auto input=toUtf8(trimCommitField(text(h,ORIGIN_URL)));
        target.clear();
        if(!input.empty())try {
            auto name=mygh::githubRepository(input);
            if(mygh::githubRepository(name)==name)target=name;
        }catch(const std::runtime_error&){}
        originDirty=target!=originalRepo || (!input.empty() && target.empty());
        bool confirm=originDirty && !target.empty();
        bool schedule=!originDirty && supportsAutomatic();
        ShowWindow(GetDlgItem(h,ORIGIN_AUTO_FETCH),active==Remote && schedule?SW_SHOWNA:SW_HIDE);
        bool publish=current && originalRepo.empty() && !originDirty && desktop.syncAction()==PUBLISH_REPO;
        ShowWindow(GetDlgItem(h,ORIGIN_CONFIRM),active==Remote && confirm?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,ORIGIN_PUBLISH),active==Remote && publish?SW_SHOWNA:SW_HIDE);
        enabled(h,ORIGIN_PUBLISH,publish && !identityDirty && !rulesDirty);
        if(active==Remote) {
            auto count=origin.value("count",0u);
            set(h,ORIGIN_CURRENT,originalRepo.empty()?L"尚未设置 origin":L"当前    ·    "+wide(originalRepo));
            set(h,ORIGIN_PREVIEW,confirm?L"目标    ·    "+wide(target):
                originDirty?L"请输入所有者/仓库名或 GitHub HTTPS 地址":
                originalRepo.empty()?L"关联已有仓库"+std::wstring(publish?L"，或在 GitHub 新建仓库":L""):L"更改地址后，抓取和推送将使用新目标。");
            set(h,ORIGIN_NOTE,count?L"切换前会在本地备份 "+std::to_wstring(count)+L" 个旧引用。分支、标签和工作区保持不变。":
                L"地址保存在本仓库的 Git 配置中，所有账号共用。");
            set(h,INFO,originDirty && fork.draft.is_object()?L"更换地址将重置 Fork 目标。保存不会联网或推送。":publish && (identityDirty || rulesDirty)?L"请先保存其他页的更改，再发布新仓库。":
                L"保存时不联网，不会推送。请在下次同步前核对账号和代理。");
            if(schedule) {
                GitJob profile;
                if(selected>=0)profile.account=accounts.at(selected);
                set(h,ORIGIN_PREVIEW,profile.route());
                set(h,ORIGIN_NOTE,L"只对当前档案和工作树生效。更换远程地址后需重新开启。");
                set(h,INFO,automaticDraft?L"仅在当前仓库窗口处于前台时抓取。不会自动拉取、合并或推送。":
                    L"仅手动抓取。自动抓取可更新远程跟踪分支，不更改本地文件。");
            }
            if(sharedConfig)set(h,INFO,L"此工作树与当前仓库共用远程地址。请在当前仓库中修改地址。");
        }
        return !originDirty || (confirm && IsDlgButtonChecked(h,ORIGIN_CONFIRM)==BST_CHECKED);
    }
    void validate(HWND h) {
        if(changing || task.valid())return;
        bool valid=true;
        auto profile=gitSettings();
        if(review.is_object()) {
            auto person=value(h);
            auto primary=profile.custom()?CoAuthor{wide(profile.name),wide(profile.email)}:person;
            auto label=profile.custom()?L"档案优先    ·    ":L"提交预览    ·    ";
            set(h,IDENTITY_PREVIEW,label+(primary.valid()?primary.identity():std::wstring(L"尚未设置完整身份")));
            auto& original=review.at("local");
            identityDirty=custom?(original.value("name","")!=toUtf8(person.name) ||
                original.value("email","")!=toUtf8(person.email)):!original.empty();
            valid=!identityDirty || !custom || (person.valid() && toUtf8(person.name).size()<=1024 && toUtf8(person.email).size()<=1024);
        }
        rulesDirty=canEdit() && originalRules!=text(h,RULES_EDITOR);
        bool remoteReady=remoteValid(h);
        bool stale=!originDirty && fork.draft.is_object() && fork.draft!=fork.candidate;
        enabled(h,IDOK,stillOpen() && !(sharedConfig && (identityDirty || originDirty)) && valid && remoteReady && !stale && !fork.lookup.valid() &&
            (identityDirty || rulesDirty || originDirty || fork.dirty() || automaticDirty()));
        set(h,RULES_PENDING,!valid?L"请核对 Git 配置中的姓名和邮箱":!remoteReady?L"请核对并确认远程仓库":
            stale?L"请重新选择 Fork 目标":automaticDirty()?(identityDirty || rulesDirty || fork.dirty()?L"将保存多页设置":
                automaticDraft?L"将开启自动抓取":L"将关闭自动抓取"):fork.dirty() && !originDirty?(identityDirty || rulesDirty?L"将保存多页设置":L"Fork 目标有更改"):
            originDirty?(identityDirty || rulesDirty?L"将保存多页设置":L"远程仓库有更改"):
            identityDirty && rulesDirty?L"将保存 Git 配置和忽略文件":
            identityDirty?L"Git 配置有更改":rulesDirty?L"忽略文件有更改":L"");
        if(active==Fork){fork.displayPage(h,originDirty);return;}
        if(active==Remote)return;
        if(active==Ignore) {
            if(!rules.is_object()){set(h,INFO,rulesError);return;}
            std::wstring format=rules.value("exists",false)?L"UTF-8":L"新建 .gitignore";
            if(rules.value("bom",false))format+=L" BOM";
            format+=rules.value("crlf",false)?L"   ·   CRLF":L"   ·   LF";
            auto note=!canEdit()?L"当前为只读，请切换到本地分支并完成未结束的 Git 操作。":
                rulesDirty && text(h,RULES_EDITOR).empty()?L"保存将清空文件内容，保留 .gitignore 文件。":
                rules.value("staged",false)?L"只改工作区，保留已暂存的版本。":L"仅保存到工作区，不自动暂存。";
            set(h,INFO,format+L"    ·    "+note);
        } else if(!review.is_object())set(h,INFO,identityError);
        else set(h,INFO,sharedConfig?L"与当前仓库共用 Git 配置。请在当前仓库中修改提交身份。":!valid?L"请填写有效的姓名和邮箱。":
            profile.custom()?L"当前档案已指定提交身份。仓库设置仍会影响其他 Git 工具和附注标签。":
            custom?L"仅写入此仓库的 Git 配置。所有使用该仓库的账号和工具都能读取。":
            identityDirty?L"保存将移除此仓库的姓名和邮箱，恢复 Git 默认配置。":
            L"默认值由 Git 提供。更改此仓库的设置不会修改全局配置。");
    }
    void page(HWND h,Page next) {
        active=next;
        send(h,OPT_NAV,LB_SETCURSEL,next);
        for(int id:{ORIGIN_CAPTION,ORIGIN_URL,ORIGIN_CURRENT,ORIGIN_PREVIEW,ORIGIN_NOTE})
            ShowWindow(GetDlgItem(h,id),next==Remote && origin.is_object()?SW_SHOWNA:SW_HIDE);
        for(int id:{IDENTITY_INHERIT,IDENTITY_LOCAL,OPT_NAME,OPT_EMAIL,AUTHOR_NAME,AUTHOR_EMAIL,IDENTITY_PREVIEW})
            ShowWindow(GetDlgItem(h,id),next==Identity?SW_SHOWNA:SW_HIDE);
        for(int id:{RULES_HINT,RULES_HELP,RULES_EDITOR})ShowWindow(GetDlgItem(h,id),next==Ignore?SW_SHOWNA:SW_HIDE);
        for(int id:{FORK_ROUTE,FORK_CHECK,FORK_SELF,FORK_PARENT,FORK_STATUS,FORK_EFFECT})
            ShowWindow(GetDlgItem(h,id),next==Fork?SW_SHOWNA:SW_HIDE);
        if(next==Ignore)updateBodyScroll(h,RULES_EDITOR);
        set(h,HEADING,(next==Fork?L"Fork 贡献目标    ·    ":next==Remote?L"远程仓库    ·    ":next==Ignore?L".gitignore    ·    ":L"Git 提交身份    ·    ")+repositoryTitle(path));
        validate(h);InvalidateRect(h,nullptr,TRUE);
    }
    void select(HWND h,bool local) {
        if(custom)draft={text(h,AUTHOR_NAME),text(h,AUTHOR_EMAIL)};
        custom=local;changing=true;
        CheckRadioButton(h,IDENTITY_INHERIT,IDENTITY_LOCAL,custom?IDENTITY_LOCAL:IDENTITY_INHERIT);
        send(h,AUTHOR_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)(custom?L"提交姓名":L"Git 未设置默认姓名"));
        send(h,AUTHOR_EMAIL,EM_SETCUEBANNER,TRUE,(LPARAM)(custom?L"name@example.com":L"Git 未设置默认邮箱"));
        auto& person=custom?draft:defaults;
        set(h,AUTHOR_NAME,person.name);set(h,AUTHOR_EMAIL,person.email);
        enable(h,true);changing=false;
        validate(h);
    }
    void start(HWND h,bool save) {
        Json identity,ignore,remote;
        if(!save) {
            identity={{"op","repositoryIdentity"}};
            ignore={{"op","readIgnore"}};
            remote={{"op","repositoryOrigin"}};
        } else {
            if(originDirty)remote={{"op","saveRepositoryOrigin"},{"confirmed",true},{"url",target},{"review",origin}};
            if(identityDirty) {
                auto person=value(h);
                identity={{"op","saveRepositoryIdentity"},{"review",review},{"confirmed",true},{"custom",custom},
                          {"name",toUtf8(person.name)},{"email",toUtf8(person.email)}};
            }
            if(rulesDirty) {
                auto lines=text(h,RULES_EDITOR);
                auto utf8=toUtf8(lines);
                if(wide(utf8)!=lines){page(h,Ignore);set(h,INFO,L"规则含无效字符，请核对后重试。");return;}
                ignore={{"op","saveIgnore"},{"review",rules.at("review")},{"version",rules.at("version")},
                        {"confirmed",true},{"text",std::move(utf8)}};
            }
        }
        if(save && (!stillOpen() || (sharedConfig && (identityDirty || originDirty)) || fetching.job)) {
            enabled(h,IDOK,false);set(h,INFO,L"仓库或档案状态已变化，请重新打开设置。");return;
        }
        bool updateFork=save && !originDirty && fork.dirty();
        bool updateSchedule=save && automaticDirty();
        task=std::async(std::launch::async,[folder=path,activePath=workspace,listed=!current,save,updateFork,updateSchedule,
            reference=checkout,a=std::move(identity),b=std::move(ignore),c=std::move(remote)]() mutable {
            Json result=Json::object();
            if(listed) {
                if(!save) {
                    std::error_code ec;
                    if(!activePath.empty())activePath=utfPath(std::filesystem::absolute(wide(activePath),ec));
                    auto target=ec?Json::object():mygh::local(folder,{{"op","repositorySettingsTarget"},{"activePath",activePath}});
                    if(!target.value("ok",false)) {
                        result["unavailable"]=target.value("error","无法核对工作树，请先打开目标仓库");
                        return result;
                    }
                    reference=target.at("checkoutReference");
                    result["target"]=std::move(target);
                }
                for(auto request:{&a,&b,&c})if(request->is_object())(*request)["settingsCheckout"]=reference;
            }
            if(b.is_object()) {
                result["rules"]=mygh::local(folder,b);
                if(save && !result.at("rules").value("ok",false))return result;
            }
            if(a.is_object()) {
                result["identity"]=mygh::local(folder,a);
                if(save && !result.at("identity").value("ok",false))return result;
            }
            if(c.is_object())result["origin"]=mygh::local(folder,c);
            if(updateFork || updateSchedule) {
                Json query={{"op","syncStatus"}};
                if(reference.is_object())query["restoreCheckout"]=reference;
                result["verifyLibrary"]=mygh::local(folder,query);
            }
            return result;
        });
        saving=save;enable(h,false);
        set(h,INFO,save?L"正在保存仓库设置…":L"正在读取仓库设置…");
    }
    void loaded(HWND h,const Json& result) {
        if(!stillOpen() || result.contains("unavailable")) {
            set(h,HEADING,L"仓库设置    ·    "+repositoryTitle(path));
            set(h,INFO,wide(result.value("unavailable","仓库或档案状态已变化，请重新打开设置。")));
            set(h,IDCANCEL,L"关闭");SetFocus(GetDlgItem(h,IDCANCEL));return;
        }
        if(!current) {
            checkout=result.at("target").at("checkoutReference");
            sharedConfig=result.at("target").at("sharedConfig").get<bool>();
            if(sharedConfig)set(h,ORIGIN_CAPTION,L"GitHub 仓库地址（共享，只读）");
        }
        const auto& remote=result.at("origin");
        if(remote.value("ok",false)) {
            origin=remote.at("review");
            auto url=origin.value("url","");
            if(!url.empty())originalRepo=mygh::githubRepository(url);
            if(!current) {
                fork.bind(path,originalRepo);
                if(fork.available())send(h,OPT_NAV,LB_ADDSTRING,0,(LPARAM)names[Fork]);
            }
            automaticBefore=automaticDraft=supportsAutomatic() && repoLibrary.automatic(path,originalRepo,checkout);
            CheckDlgButton(h,ORIGIN_AUTO_FETCH,automaticDraft?BST_CHECKED:BST_UNCHECKED);
            changing=true;set(h,ORIGIN_URL,wide(url));changing=false;
        } else originError=wide(remote.value("error","无法读取 origin"));
        const auto& file=result.at("rules");
        if(file.value("ok",false)) {
            originalRules=wide(file.value("text",""));
            changing=true;set(h,RULES_EDITOR,originalRules);changing=false;
            send(h,RULES_EDITOR,EM_SETSEL,0,0);
            if(text(h,RULES_EDITOR)!=originalRules)rulesError=L"无法完整显示忽略规则，请使用外部编辑器。";
            else if(current && file.at("version")!=desktop.version)rulesError=L"仓库状态已变化，请关闭设置并按 F5 刷新。";
            else {rules=file;rules.erase("text");}
        } else rulesError=wide(file.value("error","无法读取 .gitignore"));
        auto& identity=result.at("identity");
        if(identity.value("ok",false)) {
            review=identity.at("review");
            auto& base=review.at("defaults");auto& local=review.at("local");
            defaults={wide(base.value("name","")),wide(base.value("email",""))};
            draft={wide(local.value("name",base.value("name",""))),wide(local.value("email",base.value("email","")))};
            select(h,!local.empty());
        } else identityError=wide(identity.value("error","无法读取 Git 配置"));
        enable(h,true);page(h,active);
        auto focus=sharedConfig?OPT_NAV:active==Remote && origin.is_object()?ORIGIN_URL:
            active==Identity && review.is_object()?(custom?IDENTITY_LOCAL:IDENTITY_INHERIT):OPT_NAV;
        SendMessageW(h,WM_NEXTDLGCTL,(WPARAM)GetDlgItem(h,focus),TRUE);
        SendMessageW(h,DM_SETDEFID,IDOK,0);
    }
    void poll(HWND h) {
        if(fork.poll())validate(h);
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        auto result=task.get();
        if(!std::exchange(saving,false)){loaded(h,result);return;}
        auto failed=[&](Page file,const Json& reply) {
            enable(h,true);page(h,file);
            std::wstring prefix=rulesSaved?L"忽略文件已保存。":L"";
            if(identitySaved)prefix+=L"Git 配置已保存。";
            set(h,INFO,prefix+wide(reply.value("error","保存失败")));
            if(rulesSaved || identitySaved)set(h,IDCANCEL,L"关闭");
            SendMessageW(h,WM_NEXTDLGCTL,(WPARAM)GetDlgItem(h,OPT_NAV),TRUE);
        };
        if(result.contains("rules")) {
            auto& saved=result.at("rules");
            if(!saved.value("ok",false)){failed(Ignore,saved);return;}
            originalRules=text(h,RULES_EDITOR);
            rules["review"]=saved.at("review");rules["exists"]=true;rulesSaved=true;
        }
        if(result.contains("identity")) {
            auto& saved=result.at("identity");
            if(!saved.value("ok",false)){failed(Identity,saved);return;}
            savedIdentity={wide(saved.value("author","")),wide(saved.value("email",""))};
            auto person=value(h);
            review["local"]=custom?Json{{"name",toUtf8(person.name)},{"email",toUtf8(person.email)}}:Json::object();
            identitySaved=true;
        }
        if(result.contains("origin")) {
            originAttempted=true;
            auto& saved=result.at("origin");
            if(!saved.value("ok",false)){failed(Remote,saved);return;}
            savedRepo=saved.at("repo").get<std::string>();
        }
        if(result.contains("verifyLibrary")) {
            const auto& verified=result.at("verifyLibrary");
            auto actual=verified.value("origin",Json::object()).value("repo","");
            bool schedule=automaticDirty();
            if(!verified.value("ok",false) || actual!=fork.source || settingsOwner()!=fork.account ||
               !stillOpen() ||
               (schedule && (!supportsAutomatic() || verified.value("checkoutReference",Json(nullptr))!=checkout)) ||
               !editLibrary(h,[&](auto& list){
                   if(fork.dirty())list.setParent(path,fork.source,fork.saved,fork.draft);
                   if(schedule)list.setAutomatic(path,originalRepo,checkout,automaticDraft);
               })) {
                if(schedule)failed(Remote,{{"error","无法更新自动抓取，请重新打开仓库并核对目标。"}});
                else failed(Fork,{{"error","无法更新 Fork 目标，请关闭设置后重新打开仓库。"}});
                return;
            }
            forkSaved=fork.dirty();automaticSaved=schedule;
        }
        EndDialog(h,IDOK);
    }
};

INT_PTR CALLBACK repositorySettingsProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<RepositorySettings*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<RepositorySettings*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        if(!form->current) {
            SetWindowTextW(h,(L"仓库设置  ·  "+repositoryTitle(form->path)).c_str());
            set(h,HEADING,L"仓库设置    ·    "+repositoryTitle(form->path));
            for(int id:{IDENTITY_LOCAL,IDENTITY_INHERIT,OPT_NAME,OPT_EMAIL,AUTHOR_NAME,AUTHOR_EMAIL,IDENTITY_PREVIEW})
                ShowWindow(GetDlgItem(h,id),SW_HIDE);
        }
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,IDENTITY_PREVIEW,WM_SETFONT,(WPARAM)compactBold,TRUE);
        send(h,RULES_EDITOR,WM_SETFONT,(WPARAM)mono,TRUE);
        send(h,RULES_EDITOR,EM_SETLIMITTEXT,512*1024);
        send(h,OPT_NAV,LB_SETITEMHEIGHT,0,px(h,36));
        for(int i=0;i<(form->fork.available()?4:3);++i)
            send(h,OPT_NAV,LB_ADDSTRING,0,(LPARAM)RepositorySettings::names[i]);
        send(h,FORK_EFFECT,WM_SETFONT,(WPARAM)compactBold,TRUE);
        send(h,FORK_STATUS,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,OPT_NAV,LB_SETCURSEL,form->active);
        send(h,ORIGIN_URL,EM_SETLIMITTEXT,256);
        send(h,ORIGIN_URL,EM_SETCUEBANNER,TRUE,(LPARAM)L"owner/repo 或 https://github.com/owner/repo.git");
        send(h,ORIGIN_PREVIEW,WM_SETFONT,(WPARAM)compactBold,TRUE);
        send(h,ORIGIN_NOTE,WM_SETFONT,(WPARAM)smallFont,TRUE);
        for(int id:{OPT_ABOUT,INFO,RULES_PENDING})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,OPT_ABOUT,wide(form->path));
        for(int id:{AUTHOR_NAME,AUTHOR_EMAIL})send(h,id,EM_SETLIMITTEXT,1024);
        if(!SetTimer(h,1,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        form->start(h,false);return TRUE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM) {
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if(w==OPT_NAV)drawSettingsTab(h,item,RepositorySettings::names,RepositorySettings::icons);
        else if(w==OPT_RULE)fill(item.hDC,item.rcItem,border());
        else return repositoryDivider(w,l);
        return TRUE;
    }
    if(msg==WM_TIMER && w==1){form->poll(h);return TRUE;}
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        if(!form->saving) {
            if(form->fork.lookup.valid())jobs.push_back({0,std::move(form->fork.lookup)});
            if(form->task.valid())jobs.push_back({0,std::move(form->task)});
            EndDialog(h,IDCANCEL);
        }
        return TRUE;
    }
    if(msg!=WM_COMMAND || form->task.valid())return FALSE;
    int id=LOWORD(w);
    if(id==OPT_NAV && HIWORD(w)==LBN_SELCHANGE)form->page(h,static_cast<RepositorySettings::Page>(send(h,OPT_NAV,LB_GETCURSEL)));
    else if(id==FORK_CHECK){form->fork.check(h);form->validate(h);}
    else if((id==FORK_SELF || id==FORK_PARENT) && HIWORD(w)==BN_CLICKED && IsWindowEnabled(GetDlgItem(h,id))) {
        form->fork.draft=id==FORK_SELF?Json(nullptr):form->fork.candidate;
        form->validate(h);
    }
    else if(id==ORIGIN_URL && HIWORD(w)==EN_CHANGE) {
        CheckDlgButton(h,ORIGIN_CONFIRM,BST_UNCHECKED);
        form->validate(h);
    } else if(id==ORIGIN_AUTO_FETCH && IsWindowVisible(GetDlgItem(h,id))) {
        form->automaticDraft=IsDlgButtonChecked(h,id)==BST_CHECKED;
        form->validate(h);
    } else if(id==ORIGIN_CONFIRM)form->validate(h);
    else if(id==ORIGIN_PUBLISH && IsWindowVisible(GetDlgItem(h,id)) && IsWindowEnabled(GetDlgItem(h,id)))EndDialog(h,ORIGIN_PUBLISH);
    else if(id==RULES_HELP)browser(h,"https://git-scm.com/docs/gitignore");
    else if(id==IDENTITY_INHERIT || id==IDENTITY_LOCAL)form->select(h,id==IDENTITY_LOCAL);
    else if((id==AUTHOR_NAME || id==AUTHOR_EMAIL || id==RULES_EDITOR) && HIWORD(w)==EN_CHANGE) {
        if(id==RULES_EDITOR && form->active==RepositorySettings::Ignore)updateBodyScroll(h,RULES_EDITOR);
        form->validate(h);
    }
    else if(id==IDOK) {
        if(IsWindowEnabled(GetDlgItem(h,IDOK)))form->start(h,true);
    } else return FALSE;
    return TRUE;
}
void openRepositorySettings(HWND h,RepositorySettings::Page initial=RepositorySettings::Remote,std::string folder=desktop.path) {
    if(fetching.job){set(h,STATUS,L"请等待抓取结束再更改仓库设置");return;}
    RepositorySettings form(std::move(folder));
    form.active=initial;
    auto action=DialogBoxParamW(app,MAKEINTRESOURCEW(REPOSITORY_SETTINGS_DIALOG),h,repositorySettingsProc,(LPARAM)&form);
    if(!form.stillOpen())return;
    if(!form.current) {
        if(!form.savedRepo.empty() && !editLibrary(h,[&](auto& list){list.updateOrigin(form.path,form.savedRepo);})) {
            set(h,STATUS,L"远程地址已写入，仓库列表未更新。请重新打开目标仓库。");return;
        }
        if(form.identitySaved || form.rulesSaved || form.forkSaved || form.automaticSaved || !form.savedRepo.empty())
            set(h,STATUS,L"已保存仓库设置    ·    "+repositoryTitle(form.path));
        return;
    }
    if(action==ORIGIN_PUBLISH){PostMessageW(h,WM_COMMAND,PUBLISH_REPO,0);return;}
    if(form.identitySaved) {
        desktop.gitAuthor=toUtf8(form.savedIdentity.name);desktop.gitEmail=toUtf8(form.savedIdentity.email);
        desktop.applyIdentity(h);
        desktop.suggest(h);
        RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
        set(h,STATUS,L"已保存仓库提交身份    ·    "+repositoryTitle(form.path));
    }
    if(form.automaticSaved)
        set(h,STATUS,form.automaticDraft?L"已为当前档案和工作树开启自动抓取":L"已关闭当前工作树的自动抓取");
    if(form.forkSaved) {
        desktop.suggest(h);
        RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
        set(h,STATUS,L"贡献目标    ·    "+wide(desktop.contributionRepo()));
    }
    if(form.rulesSaved) {
        desktop.ignoreEdited(form.rules.value("staged",false));
        desktop.notice=form.identitySaved?L"已保存仓库提交身份和 .gitignore":L"已保存 .gitignore    ·    暂存区保持不变";
    }
    if(form.originAttempted) {
        fetchNotice.dismiss(h);
        localView.clearCompare();
        desktop.trackingNames=Json::array();desktop.trackingTips=Json::object();
        desktop.origin=Json::object();
        if(!form.savedRepo.empty()) {
            desktop.origin["repo"]=form.savedRepo;
            desktop.notice=L"已关联 "+wide(form.savedRepo)+L"    ·    请先抓取，再核对分支";
            if(!editLibrary(h,[&](auto& list){list.remember(form.path,desktop.origin);}))desktop.notice+=L"    ·    仓库列表未保存";
        } else desktop.notice=L"请核对远程仓库设置后再同步";
    }
    if(form.rulesSaved || form.originAttempted) {
        desktop.start(h,{{"op","changes"}});
    }
}
void openListedRepositorySettings(HWND h,const std::string& path) {
    if(!desktop.task.valid() && repoLibrary.contains(path))
        openRepositorySettings(h,RepositorySettings::Remote,path);
}
