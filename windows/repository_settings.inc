// This modal owns its draft and asynchronous Git operations. No account
// credentials, preferences or working tree edits are passed to the worker.
struct RepositorySettings {
    std::string path=desktop.path;
    Json review;
    CoAuthor draft,defaults,savedIdentity;
    std::future<Json> task;
    bool custom=false,changing=false,saving=false;

    void enable(HWND h,bool ready) {
        for(int id:{IDENTITY_INHERIT,IDENTITY_LOCAL})enabled(h,id,ready);
        for(int id:{AUTHOR_NAME,AUTHOR_EMAIL})enabled(h,id,ready && custom);
        enabled(h,IDCANCEL,!saving);
        if(!ready)enabled(h,IDOK,false);
    }
    CoAuthor value(HWND h) const {
        return {trimCommitField(text(h,AUTHOR_NAME)),trimCommitField(text(h,AUTHOR_EMAIL))};
    }
    void validate(HWND h) {
        if(changing || !review.is_object() || task.valid())return;
        auto person=value(h);
        auto profile=gitSettings();
        auto primary=profile.custom()?CoAuthor{wide(profile.name),wide(profile.email)}:person;
        auto label=profile.custom()?L"档案优先    ·    ":L"提交预览    ·    ";
        set(h,IDENTITY_PREVIEW,label+(primary.valid()?primary.identity():std::wstring(L"尚未设置完整身份")));
        auto& original=review.at("local");
        bool valid=!custom || (person.valid() && toUtf8(person.name).size()<=1024 && toUtf8(person.email).size()<=1024);
        bool changed=custom?(original.value("name","")!=toUtf8(person.name) || original.value("email","")!=toUtf8(person.email)):!original.empty();
        enabled(h,IDOK,valid && changed);
        set(h,INFO,!valid?L"请填写有效的姓名和邮箱。":
            profile.custom()?L"当前档案已指定提交身份。仓库设置仍会影响其他 Git 工具和附注标签。":
            custom?L"仅写入此仓库的 Git 配置。所有使用该仓库的账号和工具都能读取。":
            changed?L"保存将移除此仓库的姓名和邮箱，恢复 Git 默认配置。":
            L"默认值由 Git 提供。更改此仓库的设置不会修改全局配置。");
    }
    void select(HWND h,bool local) {
        if(custom)draft={text(h,AUTHOR_NAME),text(h,AUTHOR_EMAIL)};
        custom=local;
        changing=true;
        CheckRadioButton(h,IDENTITY_INHERIT,IDENTITY_LOCAL,custom?IDENTITY_LOCAL:IDENTITY_INHERIT);
        send(h,AUTHOR_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)(custom?L"提交姓名":L"Git 未设置默认姓名"));
        send(h,AUTHOR_EMAIL,EM_SETCUEBANNER,TRUE,(LPARAM)(custom?L"name@example.com":L"Git 未设置默认邮箱"));
        auto& person=custom?draft:defaults;
        set(h,AUTHOR_NAME,person.name);set(h,AUTHOR_EMAIL,person.email);
        enable(h,true);changing=false;
        validate(h);
    }
    void start(HWND h,bool save) {
        Json request={{"op","repositoryIdentity"}};
        if(save) {
            auto person=value(h);
            request={{"op","saveRepositoryIdentity"},{"review",review},{"confirmed",true},{"custom",custom},
                     {"name",toUtf8(person.name)},{"email",toUtf8(person.email)}};
        }
        task=std::async(std::launch::async,[folder=path,q=std::move(request)]{return mygh::local(folder,q);});
        saving=save;enable(h,false);
        set(h,INFO,save?L"正在保存仓库配置…":L"正在读取 Git 配置…");
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        auto result=task.get();
        bool saved=std::exchange(saving,false);
        if(!result.value("ok",false)) {
            enable(h,review.is_object());
            if(review.is_object())validate(h);
            set(h,INFO,wide(result.value("error","无法读取 Git 配置")));
            return;
        }
        if(saved) {
            savedIdentity={wide(result.value("author","")),wide(result.value("email",""))};
            EndDialog(h,IDOK);return;
        }
        review=result.at("review");
        auto& base=review.at("defaults");auto& local=review.at("local");
        defaults={wide(base.value("name","")),wide(base.value("email",""))};
        draft={wide(local.value("name",base.value("name",""))),wide(local.value("email",base.value("email","")))};
        select(h,!local.empty());
        SendMessageW(h,WM_NEXTDLGCTL,(WPARAM)GetDlgItem(h,custom?IDENTITY_LOCAL:IDENTITY_INHERIT),TRUE);
        SendMessageW(h,DM_SETDEFID,IDOK,0);
    }
};

INT_PTR CALLBACK repositorySettingsProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<RepositorySettings*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<RepositorySettings*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,IDENTITY_PREVIEW,WM_SETFONT,(WPARAM)compactBold,TRUE);
        for(int id:{OPT_ABOUT,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,HEADING,L"Git 提交身份    ·    "+repositoryTitle(form->path));
        set(h,OPT_ABOUT,wide(form->path));
        for(int id:{AUTHOR_NAME,AUTHOR_EMAIL})send(h,id,EM_SETLIMITTEXT,1024);
        if(!SetTimer(h,1,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        form->start(h,false);return TRUE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg==WM_TIMER && w==1){form->poll(h);return TRUE;}
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        if(!form->saving) {
            if(form->task.valid())jobs.push_back({0,std::move(form->task)});
            EndDialog(h,IDCANCEL);
        }
        return TRUE;
    }
    if(msg!=WM_COMMAND || form->task.valid() || !form->review.is_object())return FALSE;
    int id=LOWORD(w);
    if(id==IDENTITY_INHERIT || id==IDENTITY_LOCAL)form->select(h,id==IDENTITY_LOCAL);
    else if((id==AUTHOR_NAME || id==AUTHOR_EMAIL) && HIWORD(w)==EN_CHANGE)form->validate(h);
    else if(id==IDOK) {
        if(IsWindowEnabled(GetDlgItem(h,IDOK)))form->start(h,true);
    } else return FALSE;
    return TRUE;
}
void openRepositorySettings(HWND h) {
    RepositorySettings form;
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(REPOSITORY_SETTINGS_DIALOG),h,repositorySettingsProc,(LPARAM)&form)==IDOK &&
       localMode && desktop.path==form.path) {
        desktop.gitAuthor=toUtf8(form.savedIdentity.name);desktop.gitEmail=toUtf8(form.savedIdentity.email);
        desktop.applyIdentity();
        desktop.suggest(h);
        RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
        set(h,STATUS,L"已保存仓库提交身份    ·    "+repositoryTitle(form.path));
    }
}
