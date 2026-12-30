// The account belongs to this modal operation only. The active workspace,
// drafts, saved selection and network settings stay with their original owner.
struct Publication {
    GitJob job;
    std::future<Json> owners;
    Json orgs=Json::array();
    int account=-1,org=-1;
    bool valid=false;
    void discardLookup() {
        if(owners.valid())jobs.push_back({0,std::move(owners)});
    }
    const Json& owner() const {return org<0?job.account:orgs.at(org);}
    bool privateRepo(HWND h) const {return IsDlgButtonChecked(h,PUBLISH_PRIVATE)==BST_CHECKED;}
    void preview(HWND h) {
        if(account<0) {
            valid=false;enabled(h,IDOK,false);
            set(h,REPO_LOCATION,L"请选择发布账号，再核对组织和仓库名称。");
            set(h,INFO,wide(job.query.at("version").value("branch","")));
            return;
        }
        auto raw=text(h,REPO_NAME);
        std::string name;
        bool letter=false;
        for(auto c:raw) {
            bool ascii=(c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z') || (c>=L'0' && c<=L'9');
            letter|=ascii;
            if(c>=0xdc00 && c<=0xdfff)continue;
            name+=ascii || c==L'-' || c==L'_' || c==L'.'?char(c):'-';
        }
        std::string repo=owner().value("login","")+"/"+name;
        valid=letter && name.size()<=100 && !name.ends_with(".git");
        if(valid)try {valid=mygh::githubRepository(repo)==repo;}catch(...){valid=false;}
        enabled(h,IDOK,valid);
        set(h,PUBLISH_ORG,org<0?L"无    ·    个人账号":wide(owner().value("login","")));
        auto& version=job.query.at("version");
        auto detail=wide(version.value("branch",""))+L"    ·    "+wide(version.value("head","").substr(0,7));
        set(h,INFO,detail);
        if(!valid) {
            set(h,REPO_LOCATION,name.ends_with(".git")?L"请去掉仓库名称末尾的 .git":
                name.size()>100?L"仓库名称不能超过 100 个字符。":L"请填写包含英文字母或数字的仓库名称。");
            return;
        }
        auto visibility=privateRepo(h)?L"私有":L"公开";
        set(h,REPO_LOCATION,std::wstring(visibility)+(raw==wide(name)?L"    ·    ":L"    ·    将创建为    ")+wide(repo));
        job.query.update(Json{{"repo",repo},{"private",privateRepo(h)},{"personal",org<0},
            {"ownerId",owner().at("id")},{"confirmedId",job.account.at("id")},{"description",readField(h,REPO_DESCRIPTION)}});
    }
    void selectProfile(HWND h,int index) {
        discardLookup();
        account=index;org=-1;orgs=Json::array();
        CheckDlgButton(h,PUBLISH_PRIVATE,BST_CHECKED);
        if(index<0) {
            set(h,PUBLISH_ACCOUNT,L"选择 OAuth 或 Token 账号…");
            set(h,PUBLISH_ORG,L"未选择账号");enabled(h,PUBLISH_ORG,false);
            set(h,PUBLISH_HINT,L"选择账号后加载");
            preview(h);return;
        }
        job.account=accounts.at(index);
        set(h,PUBLISH_ACCOUNT,job.route());
        set(h,PUBLISH_HINT,L"正在获取组织…");
        enabled(h,PUBLISH_ORG,false);
        preview(h);
#ifdef MYGH_SCREEN_FIXTURE
        orgs.push_back({{"login",index==0?"octo-lab":"cloud-team"},{"id","819"}});
        set(h,PUBLISH_HINT,L"");enabled(h,PUBLISH_ORG,true);
#else
        owners=request(job.account,{{"op","publishOwners"}});
#endif
    }
    void poll(HWND h) {
        if(!owners.valid() || owners.wait_for(0s)!=std::future_status::ready)return;
        auto result=owners.get();
        if(!result.value("ok",false)) {
            set(h,PUBLISH_HINT,L"未能读取组织，可发布到个人账号");return;
        }
        orgs=std::move(result.at("orgs"));
        enabled(h,PUBLISH_ORG,!orgs.empty());
        set(h,PUBLISH_HINT,orgs.empty()?L"此账号没有可见组织":orgs.size()==100?L"仅显示前 100 个组织":L"");
    }
    void choose(HWND h,int id) {
        auto menu=CreatePopupMenu();
        if(id==PUBLISH_ACCOUNT) {
            for(int i=0;i<int(accounts.size());++i) {
                if(accounts.at(i).contains("sshRepo"))continue;
                AppendMenuW(menu,MF_STRING|(i==account?MF_CHECKED:0),i+1,menuText(profileTitle(i)+L"    ·    "+routeName(accounts.at(i))).c_str());
            }
            int result=popup(h,id,menu);
            if(result>0 && result-1!=account)selectProfile(h,result-1);
        } else {
            AppendMenuW(menu,MF_STRING|(org<0?MF_CHECKED:0),1,L"无（个人账号）");
            for(int i=0;i<int(orgs.size());++i)
                AppendMenuW(menu,MF_STRING|(i==org?MF_CHECKED:0),i+2,wide(orgs.at(i).value("login","")).c_str());
            int result=popup(h,id,menu);
            if(result>0){org=result-2;preview(h);}
        }
    }
    std::wstring summary() const {
        auto& q=job.query;
        auto& v=q.at("version");
        auto result=job.route()+L"    ·    仅用于本次发布\n\n";
        result+=q.at("private").get<bool>()?L"私有仓库    ":L"公开仓库（任何人都能看到）    ";
        result+=wide(q.value("repo",""))+L"\n分支    "+wide(v.value("branch",""))+L"    ·    "+wide(v.value("head","").substr(0,12));
        return result+L"\n\n创建 GitHub 仓库并推送此分支的完整提交历史？\n请先检查历史中有无敏感信息。未提交文件不会上传。\n如需上传 Git LFS 原件，将在创建仓库后另行确认。推送可能触发 GitHub Actions。";
    }
    static LRESULT CALLBACK colors(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto result=DefSubclassProc(h,msg,w,l);
        if(msg==WM_CTLCOLORSTATIC && GetDlgCtrlID(HWND(l))==REPO_LOCATION) {
            auto& form=*reinterpret_cast<Publication*>(data);
            SetTextColor(HDC(w),!form.valid?(dark?RGB(255,123,114):RGB(175,34,43)):
                form.privateRepo(h)?accent:dark?RGB(227,179,65):RGB(137,87,0));
        }
        return result;
    }
};
INT_PTR CALLBACK publishProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<Publication*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<Publication*>(l);
        styleDialog(h);
        SetWindowSubclass(h,Publication::colors,3,DWORD_PTR(form));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{INFO,REPO_LOCATION,PUBLISH_HINT,REPO_GUIDE})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,REPO_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 desktop-notes");
        send(h,REPO_DESCRIPTION,EM_SETCUEBANNER,TRUE,(LPARAM)L"简单介绍这个项目");
        set(h,REPO_NAME,std::filesystem::u8path(form->job.path).filename().wstring());
        SetWindowLongPtrW(h,DWLP_USER,l);
        if(!SetTimer(h,1,100,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        form->selectProfile(h,form->account);
        SetFocus(GetDlgItem(h,form->account<0?PUBLISH_ACCOUNT:REPO_NAME));send(h,REPO_NAME,EM_SETSEL,0,-1);return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM && (w==REPO_DIVIDER || w==REPO_BADGE)) {
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        fill(item.hDC,item.rcItem,surface);
        if(w==REPO_BADGE)glyph(item.hDC,PUBLISH_REPO,0,0,px(h,20),accent);
        else fill(item.hDC,{0,0,item.rcItem.right,1},border());
        return TRUE;
    }
    if(msg==WM_TIMER){form->poll(h);return TRUE;}
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==PUBLISH_ACCOUNT || id==PUBLISH_ORG){form->choose(h,id);return TRUE;}
    if(id==PUBLISH_PRIVATE || HIWORD(w)==EN_CHANGE){form->preview(h);return TRUE;}
    if(id==IDOK) {
        form->preview(h);
        if(form->valid && MessageBoxW(h,form->summary().c_str(),L"确认发布仓库",
            MB_YESNO|MB_DEFBUTTON2|(form->privateRepo(h)?MB_ICONQUESTION:MB_ICONWARNING))==IDYES) {
            form->job.query["confirmed"]=true;EndDialog(h,IDOK);
        }
        return TRUE;
    }
    return FALSE;
}
void publishRepository(HWND h) {
    if(desktop.syncAction()!=PUBLISH_REPO)return;
    Publication form;
    if(selected>=0 && !accounts.at(selected).contains("sshRepo"))form.account=selected;
    if(std::none_of(accounts.begin(),accounts.end(),[](const Json& item){return !item.contains("sshRepo");})) {
        Editor login;login.data=Json::object();login.quick=true;login.forPublish=true;
        if(editAccount(h,login)!=IDOK)return;
        accounts.push_back(login.data);
        if(login.data.contains("sshRepo")){set(h,STATUS,L"发布仓库需要 OAuth 或 Token 账号");return;}
        form.account=int(accounts.size())-1;
    }
    auto& job=form.job;
    job.title=L"发布仓库";job.path=desktop.path;
    job.query={{"op","publishRepository"},{"version",desktop.version}};
    auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(PUBLISH_DIALOG),h,publishProc,(LPARAM)&form);
    form.discardLookup();
    if(result!=IDOK || !job.query.value("confirmed",false))return;
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(SYNC_DIALOG),h,syncProc,(LPARAM)&job)!=IDOK) {
        set(h,STATUS,L"无法打开发布进度窗口");return;
    }
    if(!job.result.value("ok",false)) {
        auto error=wide(job.result.value("error","无法完成发布"));
        MessageBoxW(h,error.c_str(),L"发布仓库",MB_ICONWARNING);
        desktop.notice=error;
    } else desktop.notice=wide(job.result.value("warning","已发布到 "+job.query.value("repo","")));
    if(job.result.value("ok",false) || job.result.value("stage","")=="linked") {
        if(!editLibrary(h,[&](auto& list){list.remember(job.path,job.query);}))desktop.notice+=L"    ·    仓库列表未保存";
    }
    desktop.start(h,localLog?localView.historyRequest():Json{{"op","changes"}},localLog);
}
