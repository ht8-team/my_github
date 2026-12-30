// Each selection owns its identity edits. No network profile, access token or
// decrypted signing key is needed to preview the local repository.
struct NewRepositoryForm {
    std::future<LocalResult> task;
    Json request,defaults;
    std::string parent,path,branch="main",owner,issue;
    struct Draft {std::wstring name,email;bool commit,sign;};
    std::map<std::string,Draft> drafts;
    std::string publicKey;
    bool switching=false,required=false,wantsSign=false,openAsProfile=false;
    int account=-1;
    RepositoryLocations locations;
    RepositorySuggestion suggestion;
    bool manualPath=false,settingPath=false,inactive=false;
    size_t ignore=0,license=0;
    ULONGLONG due=0;
    bool pending=false,writing=false,valid=false,nested=false,error=false;
    static LRESULT CALLBACK colors(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto result=DefSubclassProc(h,msg,w,l);
        if(msg==WM_CTLCOLORSTATIC) {
            auto& form=*reinterpret_cast<NewRepositoryForm*>(data);
            auto id=GetDlgCtrlID(HWND(l));
            if(id==REPO_LOCATION && form.error)SetTextColor(HDC(w),dark?RGB(255,123,114):RGB(175,34,43));
            if(id==REPO_GUIDE && form.nested)SetTextColor(HDC(w),dark?RGB(227,179,65):RGB(137,87,0));
        }
        return result;
    }
    static std::wstring title(std::string_view name){return name.empty()?L"无":wide(std::string(name));}
    static bool checked(HWND h,int id){return IsDlgButtonChecked(h,id)==BST_CHECKED;}
    void selectProfile(HWND h,int index) {
        if(writing)return;
        switching=true;
        if(!owner.empty())drafts[owner]={text(h,AUTHOR_NAME),text(h,AUTHOR_EMAIL),checked(h,REPO_COMMIT),wantsSign};
        account=index;
        owner=profileId(index);
        auto profile=preferences.forAccount(owner);
        auto policy=defaults.value("signingPolicy",Json::object());
        issue=signingIssue(policy,profile);
        required=policy.value("required",false);
        publicKey=profile.key.publicKey;
        branch=profile.branch;
        auto name=wide(profile.custom()?profile.name:defaults.value("user.name",""));
        auto email=wide(profile.custom()?profile.email:defaults.value("user.email",""));
        auto& draft=drafts.try_emplace(owner,Draft{name,email,!name.empty() && !email.empty(),profile.sign}).first->second;
        set(h,REPO_PROFILE,profileTitle(index));
        CheckDlgButton(h,REPO_USE_ACCOUNT,BST_UNCHECKED);
        updateDestination(h);
        set(h,AUTHOR_NAME,draft.name);set(h,AUTHOR_EMAIL,draft.email);
        CheckDlgButton(h,REPO_COMMIT,issue.empty() && draft.commit?BST_CHECKED:BST_UNCHECKED);
        wantsSign=required || draft.sign;
        set(h,SIGN_STATUS,!issue.empty()?wide(issue):publicKey.empty()?L"可在「选项 → Git」中创建签名密钥":
            wide(mygh::sshsig::fingerprint(publicKey)));
        switching=false;
        changed(h);
    }
    void updateDestination(HWND h) {
        openAsProfile=account!=selected && checked(h,REPO_USE_ACCOUNT);
        int next=openAsProfile?account:selected;
        if(locations.owner!=next) {
            locations.load(next);
            if(!manualPath && text(h,CLONE_TARGET)!=locations.initial()) {
                settingPath=true;set(h,CLONE_TARGET,locations.initial());settingPath=false;
            }
        }
        auto suffix=next<0?std::wstring():L"   ·   "+routeName(accounts.at(next));
        set(h,REPO_ACCOUNT_NOTE,L"打开仓库  ·  "+profileTitle(next)+suffix);
    }
    void chooseProfile(HWND h) {
        auto menu=CreatePopupMenu();
        for(int i=-1;i<int(accounts.size());++i)
            AppendMenuW(menu,MF_STRING|(i==account?MF_CHECKED:0),i+2,menuText(profileTitle(i)).c_str());
        int item=popup(h,REPO_PROFILE,menu);
        if(item>0 && item-2!=account)selectProfile(h,item-2);
    }
    void inputs(HWND h) {
        for(int id:{REPO_NAME,CLONE_TARGET,REPO_RECENT,CLONE_PICK,REPO_DESCRIPTION,REPO_README,REPO_IGNORE,REPO_LICENSE,IDCANCEL})
            enabled(h,id,!writing);
        enabled(h,REPO_PROFILE,!writing && !accounts.empty());
        enabled(h,REPO_USE_ACCOUNT,!writing && account!=selected);
        enabled(h,REPO_COMMIT,!writing && issue.empty());
        bool canSign=checked(h,REPO_COMMIT) && issue.empty() && !publicKey.empty();
        enabled(h,SIGN_ENABLED,!writing && canSign && !required);
        CheckDlgButton(h,SIGN_ENABLED,canSign && wantsSign?BST_CHECKED:BST_UNCHECKED);
        enabled(h,AUTHOR_NAME,!writing && (license || checked(h,REPO_COMMIT)));
        enabled(h,AUTHOR_EMAIL,!writing && checked(h,REPO_COMMIT));
    }
    void changed(HWND h) {
        if(writing || switching)return;
        suggestion.show(h);
        valid=false;error=false;nested=false;enabled(h,IDOK,false);
        set(h,REPO_GUIDE,L"本地 Git    ·    "+wide(branch));
        inputs(h);
        pending=!text(h,REPO_NAME).empty();
        due=GetTickCount64()+120;
        set(h,REPO_LOCATION,pending?L"正在核对目标路径…":L"请填写仓库名称，并选择存放仓库的父目录。");
        set(h,INFO,L"仅在本机创建，不会发布到 GitHub。");
    }
    template<size_t N>
    void preset(HWND h,int id,const std::array<std::string_view,N>& options,size_t& index,bool choose) {
        if(choose) {
            auto menu=CreatePopupMenu();
            for(size_t i=0;i<N;++i)AppendMenuW(menu,MF_STRING|(i==index?MF_CHECKED:0),i+1,title(options[i]).c_str());
            int selection=popup(h,id,menu);
            if(selection<=0 || size_t(selection)>N)return;
            index=size_t(selection-1);
        }
        set(h,id,title(options[index]));
        if(choose)changed(h);
    }
    void presets(HWND h,int chosen=0) {
        preset(h,REPO_IGNORE,mygh::gitdetail::ignorePresets,ignore,chosen==REPO_IGNORE);
        preset(h,REPO_LICENSE,mygh::gitdetail::licensePresets,license,chosen==REPO_LICENSE);
    }
    void poll(HWND h) {
        if(task.valid()) {
            if(task.wait_for(0s)!=std::future_status::ready)return;
            auto data=task.get().data;
            if(writing) {
                if(data.value("ok",false)) {
                    path=data.at("path").get<std::string>();EndDialog(h,IDOK);return;
                }
                writing=false;valid=false;error=true;inputs(h);set(h,IDOK,L"创建仓库");
                set(h,REPO_LOCATION,wide(data.value("error","无法创建仓库")));
                set(h,INFO,L"请修改名称、路径或提交设置后重试。");
                SetFocus(GetDlgItem(h,REPO_NAME));return;
            }
            if(!pending && !text(h,REPO_NAME).empty()) {
                valid=data.value("ok",false);
                suggestion.show(h,data.value("alternative",""));
                error=!valid;nested=data.value("nested",false);
                if(nested)set(h,REPO_GUIDE,L"嵌套仓库    ·    "+wide(branch));
                set(h,REPO_LOCATION,valid?wide(data.value("path","")):wide(data.value("error","无法检查目标路径")));
                if(valid) {
                    auto files=std::to_wstring(data.value("count",0))+L" 个文件，含 .gitattributes";
                    set(h,INFO,files+(!checked(h,REPO_COMMIT)?L"\r\n在变更页检查后自行提交。":
                        checked(h,SIGN_ENABLED)?L"\r\n将签名并创建 Initial commit。":L"\r\n将创建本地提交 Initial commit。"));
                }
                enabled(h,IDOK,valid);
            }
        }
        if(pending && GetTickCount64()>=due) {
            pending=false;
            parent=readField(h,CLONE_TARGET);
            request={{"op","newRepository"},{"initialBranch",branch},{"name",readField(h,REPO_NAME)},{"description",readField(h,REPO_DESCRIPTION)},
                {"author",readField(h,AUTHOR_NAME)},{"email",readField(h,AUTHOR_EMAIL)},{"commit",checked(h,REPO_COMMIT)},
                {"readme",checked(h,REPO_README)},{"ignore",std::string(mygh::gitdetail::ignorePresets[ignore])},
                {"license",std::string(mygh::gitdetail::licensePresets[license])}};
            task=readLocalAsync(parent,request);
        }
    }
    void create(HWND h) {
        if(writing || !valid || pending || task.valid())return;
        std::optional<mygh::CommitSigner> signer;
        if(checked(h,REPO_COMMIT) && (checked(h,SIGN_ENABLED) || required)) {
            auto key=preferences.forAccount(owner).key;
            if(key.empty() || key.publicKey!=publicKey || !checked(h,SIGN_ENABLED)) {
                set(h,REPO_LOCATION,L"签名档案已变化，请重新打开新建窗口。");return;
            }
            request["signingKey"]=publicKey;
            signer=signing::bindKey(owner,key);
        }
        writing=true;inputs(h);enabled(h,IDOK,false);
        set(h,IDOK,L"正在创建…");set(h,INFO,L"正在准备本地文件…");
        request["confirmed"]=true;
        task=readLocalAsync(parent,request,std::move(signer));
    }
};
INT_PTR CALLBACK newRepositoryProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<NewRepositoryForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<NewRepositoryForm*>(l);
        styleDialog(h);
        SetWindowSubclass(h,NewRepositoryForm::colors,3,DWORD_PTR(form));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{INFO,REPO_GUIDE,REPO_LOCATION,SIGN_STATUS,REPO_ACCOUNT_NOTE})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,REPO_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 desktop-notes");
        send(h,REPO_DESCRIPTION,EM_SETCUEBANNER,TRUE,(LPARAM)L"简单介绍这个项目，添加 README 时会写入文件");
        send(h,CLONE_TARGET,EM_SETCUEBANNER,TRUE,(LPARAM)L"选择父目录");
        send(h,AUTHOR_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"Git 姓名");
        send(h,AUTHOR_EMAIL,EM_SETCUEBANNER,TRUE,(LPARAM)L"name@example.com");
        send(h,REPO_NAME,EM_SETLIMITTEXT,255);
        send(h,REPO_DESCRIPTION,EM_SETLIMITTEXT,512);
        form->presets(h);
        SetWindowLongPtrW(h,DWLP_USER,l);
        form->selectProfile(h,selected);
        if(!SetTimer(h,1,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        SetFocus(GetDlgItem(h,REPO_NAME));return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM && (w==REPO_DIVIDER || w==REPO_BADGE)) {
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        fill(item.hDC,item.rcItem,surface);
        if(w==REPO_BADGE)glyph(item.hDC,CREATE_REPO,0,0,px(h,20),accent);
        else fill(item.hDC,{0,0,item.rcItem.right,1},border());
        return TRUE;
    }
    if(msg==WM_ACTIVATE) {
        if(LOWORD(w)==WA_INACTIVE)form->inactive=true;
        else if(std::exchange(form->inactive,false))form->changed(h);
        return FALSE;
    }
    if(msg==WM_TIMER && w==1){form->poll(h);return TRUE;}
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        if(!form->writing)EndDialog(h,IDCANCEL);
        return TRUE;
    }
    if(msg!=WM_COMMAND || form->writing)return FALSE;
    int id=LOWORD(w);
    if(id==IDOK){form->create(h);return TRUE;}
    if(id==CLONE_TARGET && HIWORD(w)==EN_CHANGE && !form->settingPath)form->manualPath=true;
    if(id==REPO_ALTERNATIVE && !form->suggestion.target.empty()) {
        SetFocus(GetDlgItem(h,REPO_NAME));
        set(h,REPO_NAME,form->suggestion.target.filename().wstring());
        return TRUE;
    }
    if(id==CLONE_PICK || id==REPO_RECENT) {
        auto folder=id==REPO_RECENT?form->locations.choose(h):chooseDirectory(h,L"选择存放新仓库的父目录");
        if(!folder.empty())set(h,CLONE_TARGET,folder);
        return TRUE;
    }
    if(id==REPO_PROFILE){form->chooseProfile(h);return TRUE;}
    if(id==REPO_USE_ACCOUNT){form->updateDestination(h);return TRUE;}
    if(id==SIGN_ENABLED){form->wantsSign=form->required || form->checked(h,id);form->changed(h);return TRUE;}
    if(id==REPO_LICENSE || id==REPO_IGNORE){form->presets(h,id);return TRUE;}
    if(HIWORD(w)==EN_CHANGE || id==REPO_COMMIT || id==REPO_README){form->changed(h);return TRUE;}
    return FALSE;
}
void createRepository(HWND h) {
    NewRepositoryForm form;
#ifndef MYGH_SCREEN_FIXTURE
    form.defaults=mygh::local("",{{"op","repositoryDefaults"}});
#else
    form.defaults={{"user.name","Lin Chen"},{"user.email","lin@example.invalid"}};
#endif
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(CREATE_REPO_DIALOG),h,newRepositoryProc,(LPARAM)&form);
    if(form.task.valid()) {
        desktop.operation="discardPreview";desktop.task=std::move(form.task);desktop.controls(h);
    }
    if(answer==IDOK && !form.path.empty()) {
        if(form.openAsProfile)desktop.openAs(h,form.path,form.account,true);
        else desktop.open(h,form.path,true);
    }
}
