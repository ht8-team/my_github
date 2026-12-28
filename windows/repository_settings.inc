// The modal keeps independent drafts. A failure reading either file should
// leave the other page usable, and a failed save should leave the text intact.
struct RepositorySettings {
    static constexpr const wchar_t* names[]={L"Git 配置",L"忽略文件"};
    static constexpr int icons[]={BRANCH_PICK,LOCAL_CHANGES};
    std::string path=desktop.path;
    Json review,rules;
    CoAuthor draft,defaults,savedIdentity;
    std::wstring originalRules,identityError,rulesError;
    std::future<Json> task;
    bool custom=false,changing=false,saving=false,ignorePage=false;
    bool identityDirty=false,rulesDirty=false,rulesSaved=false,identitySaved=false;
    bool canEdit() const {return rules.is_object() && rules.value("editable",false);}
    void enable(HWND h,bool ready) {
        enabled(h,OPT_NAV,ready);
        for(int id:{IDENTITY_INHERIT,IDENTITY_LOCAL})enabled(h,id,ready && review.is_object());
        for(int id:{AUTHOR_NAME,AUTHOR_EMAIL})enabled(h,id,ready && review.is_object() && custom);
        enabled(h,RULES_EDITOR,ready && rules.is_object());
        send(h,RULES_EDITOR,EM_SETREADONLY,!canEdit());
        enabled(h,IDCANCEL,!saving);
        if(!ready)enabled(h,IDOK,false);
    }
    CoAuthor value(HWND h) const {
        return {trimCommitField(text(h,AUTHOR_NAME)),trimCommitField(text(h,AUTHOR_EMAIL))};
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
        enabled(h,IDOK,valid && (identityDirty || rulesDirty));
        set(h,RULES_PENDING,!valid?L"请核对 Git 配置中的姓名和邮箱":identityDirty && rulesDirty?L"将保存 Git 配置和忽略文件":
            identityDirty?L"Git 配置有更改":rulesDirty?L"忽略文件有更改":L"");
        if(ignorePage) {
            if(!rules.is_object()){set(h,INFO,rulesError);return;}
            std::wstring format=rules.value("exists",false)?L"UTF-8":L"新建 .gitignore";
            if(rules.value("bom",false))format+=L" BOM";
            format+=rules.value("crlf",false)?L"   ·   CRLF":L"   ·   LF";
            auto note=!canEdit()?L"当前为只读，请切换到本地分支并完成未结束的 Git 操作。":
                rulesDirty && text(h,RULES_EDITOR).empty()?L"保存将清空文件内容，保留 .gitignore 文件。":
                rules.value("staged",false)?L"只改工作区，保留已暂存的版本。":L"仅保存到工作区，不自动暂存。";
            set(h,INFO,format+L"    ·    "+note);
        } else if(!review.is_object())set(h,INFO,identityError);
        else set(h,INFO,!valid?L"请填写有效的姓名和邮箱。":
            profile.custom()?L"当前档案已指定提交身份。仓库设置仍会影响其他 Git 工具和附注标签。":
            custom?L"仅写入此仓库的 Git 配置。所有使用该仓库的账号和工具都能读取。":
            identityDirty?L"保存将移除此仓库的姓名和邮箱，恢复 Git 默认配置。":
            L"默认值由 Git 提供。更改此仓库的设置不会修改全局配置。");
    }
    void page(HWND h,bool ignore) {
        ignorePage=ignore;
        send(h,OPT_NAV,LB_SETCURSEL,ignore?1:0);
        for(int id:{IDENTITY_INHERIT,IDENTITY_LOCAL,OPT_NAME,OPT_EMAIL,AUTHOR_NAME,AUTHOR_EMAIL,IDENTITY_PREVIEW})
            ShowWindow(GetDlgItem(h,id),ignore?SW_HIDE:SW_SHOWNA);
        for(int id:{RULES_HINT,RULES_HELP,RULES_EDITOR})ShowWindow(GetDlgItem(h,id),ignore?SW_SHOWNA:SW_HIDE);
        if(ignore)updateBodyScroll(h,RULES_EDITOR);
        set(h,HEADING,(ignore?L".gitignore    ·    ":L"Git 提交身份    ·    ")+repositoryTitle(path));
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
        Json identity,ignore;
        if(!save) {
            identity={{"op","repositoryIdentity"}};
            ignore={{"op","readIgnore"}};
        } else {
            if(identityDirty) {
                auto person=value(h);
                identity={{"op","saveRepositoryIdentity"},{"review",review},{"confirmed",true},{"custom",custom},
                          {"name",toUtf8(person.name)},{"email",toUtf8(person.email)}};
            }
            if(rulesDirty) {
                auto lines=text(h,RULES_EDITOR);
                auto utf8=toUtf8(lines);
                if(wide(utf8)!=lines){page(h,true);set(h,INFO,L"规则含无效字符，请核对后重试。");return;}
                ignore={{"op","saveIgnore"},{"review",rules.at("review")},{"version",rules.at("version")},
                        {"confirmed",true},{"text",std::move(utf8)}};
            }
        }
        task=std::async(std::launch::async,[folder=path,save,a=std::move(identity),b=std::move(ignore)] {
            Json result=Json::object();
            if(b.is_object()) {
                result["rules"]=mygh::local(folder,b);
                if(save && !result.at("rules").value("ok",false))return result;
            }
            if(a.is_object())result["identity"]=mygh::local(folder,a);
            return result;
        });
        saving=save;enable(h,false);
        set(h,INFO,save?L"正在保存仓库设置…":L"正在读取仓库设置…");
    }
    void loaded(HWND h,const Json& result) {
        const auto& file=result.at("rules");
        if(file.value("ok",false)) {
            originalRules=wide(file.value("text",""));
            changing=true;set(h,RULES_EDITOR,originalRules);changing=false;
            send(h,RULES_EDITOR,EM_SETSEL,0,0);
            if(text(h,RULES_EDITOR)!=originalRules)rulesError=L"无法完整显示忽略规则，请使用外部编辑器。";
            else if(file.at("version")!=desktop.version)rulesError=L"仓库状态已变化，请关闭设置并按 F5 刷新。";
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
        enable(h,true);page(h,false);
        SendMessageW(h,WM_NEXTDLGCTL,(WPARAM)GetDlgItem(h,review.is_object()?(custom?IDENTITY_LOCAL:IDENTITY_INHERIT):OPT_NAV),TRUE);
        SendMessageW(h,DM_SETDEFID,IDOK,0);
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        auto result=task.get();
        if(!std::exchange(saving,false)){loaded(h,result);return;}
        auto failed=[&](bool file,const Json& reply) {
            enable(h,true);page(h,file);
            set(h,INFO,(rulesSaved?L"忽略文件已保存。":L"")+wide(reply.value("error","保存失败")));
            if(rulesSaved)set(h,IDCANCEL,L"关闭");
            SendMessageW(h,WM_NEXTDLGCTL,(WPARAM)GetDlgItem(h,OPT_NAV),TRUE);
        };
        if(result.contains("rules")) {
            auto& saved=result.at("rules");
            if(!saved.value("ok",false)){failed(true,saved);return;}
            originalRules=text(h,RULES_EDITOR);
            rules["review"]=saved.at("review");rules["exists"]=true;rulesSaved=true;
        }
        if(result.contains("identity")) {
            auto& saved=result.at("identity");
            if(!saved.value("ok",false)){failed(false,saved);return;}
            savedIdentity={wide(saved.value("author","")),wide(saved.value("email",""))};
            identitySaved=true;
        }
        EndDialog(h,IDOK);
    }
};

INT_PTR CALLBACK repositorySettingsProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<RepositorySettings*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<RepositorySettings*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,IDENTITY_PREVIEW,WM_SETFONT,(WPARAM)compactBold,TRUE);
        send(h,RULES_EDITOR,WM_SETFONT,(WPARAM)mono,TRUE);
        send(h,RULES_EDITOR,EM_SETLIMITTEXT,512*1024);
        send(h,OPT_NAV,LB_SETITEMHEIGHT,0,px(h,36));
        for(auto name:RepositorySettings::names)send(h,OPT_NAV,LB_ADDSTRING,0,(LPARAM)name);
        send(h,OPT_NAV,LB_SETCURSEL,0);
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
            if(form->task.valid())jobs.push_back({0,std::move(form->task)});
            EndDialog(h,IDCANCEL);
        }
        return TRUE;
    }
    if(msg!=WM_COMMAND || form->task.valid())return FALSE;
    int id=LOWORD(w);
    if(id==OPT_NAV && HIWORD(w)==LBN_SELCHANGE)form->page(h,send(h,OPT_NAV,LB_GETCURSEL)==1);
    else if(id==RULES_HELP)browser(h,"https://git-scm.com/docs/gitignore");
    else if(id==IDENTITY_INHERIT || id==IDENTITY_LOCAL)form->select(h,id==IDENTITY_LOCAL);
    else if((id==AUTHOR_NAME || id==AUTHOR_EMAIL || id==RULES_EDITOR) && HIWORD(w)==EN_CHANGE) {
        if(id==RULES_EDITOR && form->ignorePage)updateBodyScroll(h,RULES_EDITOR);
        form->validate(h);
    }
    else if(id==IDOK) {
        if(IsWindowEnabled(GetDlgItem(h,IDOK)))form->start(h,true);
    } else return FALSE;
    return TRUE;
}
void openRepositorySettings(HWND h) {
    RepositorySettings form;
    DialogBoxParamW(app,MAKEINTRESOURCEW(REPOSITORY_SETTINGS_DIALOG),h,repositorySettingsProc,(LPARAM)&form);
    if(!localMode || desktop.path!=form.path)return;
    if(form.identitySaved) {
        desktop.gitAuthor=toUtf8(form.savedIdentity.name);desktop.gitEmail=toUtf8(form.savedIdentity.email);
        desktop.applyIdentity();
        desktop.suggest(h);
        RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
        set(h,STATUS,L"已保存仓库提交身份    ·    "+repositoryTitle(form.path));
    }
    if(form.rulesSaved) {
        desktop.ignoreEdited(form.rules.value("staged",false));
        desktop.notice=form.identitySaved?L"已保存仓库提交身份和 .gitignore":L"已保存 .gitignore    ·    暂存区保持不变";
        desktop.start(h,{{"op","changes"}});
    }
}
