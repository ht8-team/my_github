// Profile-specific history and drafts stay separate even though the Git index
// and working directory are shared. Network access is not part of the preview.
bool canSwitchRepositoryAccount() {
    return localMode && !accounts.empty() && localView.amendSha.empty() && !localView.merging();
}
struct RepositoryAccountPicker {
    Directory list;
    int choice=-2;
    enum class Location { Current,Create,Existing };
    Location location=Location::Current;
    Json tree;
    std::string owner;
    static std::wstring title(const Json& row) {
        auto& key=row.at("identity");
        auto branch=key.value("branch","");
        return folderName(row.value("path",""))+L"    ·    "+
            wide(branch.empty()?key.value("head","").substr(0,8):branch);
    }
    void destination(HWND h,Location where,Json row=nullptr) {
        location=where;tree=std::move(row);
        bool create=location==Location::Create,existing=location==Location::Existing;
        set(h,REPO_ACCOUNT_PATH,existing?title(tree):create?L"新建独立工作树…":L"共用当前目录");
        set(h,IDOK,create?L"下一步":L"切换并打开");
        set(h,REPO_LOCATION,wide(existing?tree.value("path",""):desktop.path));
        set(h,INFO,create?L"从已提交的内容开始，原目录的改动和暂存区保持不变。\r\n工作树共享 Git 对象、分支和大部分配置。":
            existing?L"打开该档案已登记的工作树，恢复它的文件、暂存区和草稿。\r\n工作树共享 Git 对象、分支和大部分配置。":
            L"共用本地文件和暂存区。提交草稿与仓库列表按档案分开保存。\r\n切换后会重置文件和行选择，不会抓取或推送。");
    }
    std::vector<Json> registered() const {
        std::vector<Json> found;
        auto library=repositories::Library::read(recentFolder(),owner);
        for(const auto& row:localView.worktrees) {
            if(row.value("current",false) || !row.contains("identity"))continue;
            auto target=std::filesystem::path(wide(row.value("path","")));
            for(const auto& path:library.paths) {
                std::error_code ec;
                auto absolute=std::filesystem::absolute(wide(path),ec);
                if(ec || absolute.lexically_normal()!=target)continue;
                found.push_back(row);found.back()["path"]=path;break;
            }
        }
        return found;
    }
    HMENU folderMenu(const std::vector<Json>& trees) const {
        auto menu=CreatePopupMenu();
        AppendMenuW(menu,MF_STRING|(location==Location::Current?MF_CHECKED:0),1,L"共用当前目录");
        AppendMenuW(menu,MF_STRING|(location==Location::Create?MF_CHECKED:0)|(canAddWorktree()?0:MF_GRAYED),
            2,canAddWorktree()?L"新建独立工作树…":L"新建独立工作树（需先提交）");
        if(!trees.empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        for(size_t i=0;i<trees.size();++i) {
            auto item=menuText(title(trees[i])+L"\t"+wide(trees[i].value("path","")));
            AppendMenuW(menu,MF_STRING|(tree==trees[i]?MF_CHECKED:0),i+3,item.c_str());
        }
        return menu;
    }
    void chooseFolder(HWND h) {
        if(choice==selected || choice==-2)return;
        std::vector<Json> trees;
        try {trees=registered();}
        catch(...) {set(h,INFO,L"无法读取目标档案的仓库列表，请检查本机记录。");return;}
        int item=popup(h,REPO_ACCOUNT_PATH,folderMenu(trees));
        if(item==1)destination(h,Location::Current);
        if(item==2 && canAddWorktree())destination(h,Location::Create);
        if(item>=3 && size_t(item-3)<trees.size())destination(h,Location::Existing,trees[item-3]);
    }
    static std::wstring route(int index) {
        if(index<0)return L"未选择登录账号";
        const auto& profile=accounts.at(index);
        auto via=routeName(profile);
        if(profile.contains("sshRepo"))return L"SSH 只读    ·    "+via;
        return via;
    }
    void preview(HWND h) {
        auto at=send(h,ITEMS,LB_GETCURSEL);
        auto previous=choice;
        choice=size_t(at)<list.visible.size()?list.visible.at(size_t(at)):-2;
        bool empty=choice==-2;
        if(previous!=choice) {
            owner=empty?"":profileId(choice);
            destination(h,Location::Current);
        }
        enabled(h,REPO_ACCOUNT_PATH,!empty && choice!=selected);
        enabled(h,IDOK,!empty && choice!=selected);
        ShowWindow(GetDlgItem(h,REPO_ACCOUNT_EMPTY),empty?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,ITEMS),empty?SW_HIDE:SW_SHOWNA);
        InvalidateRect(h,nullptr,TRUE);
        if(empty) {
            for(int id:{REPO_ACCOUNT_ROUTE,IDENTITY_PREVIEW,SIGN_STATUS})set(h,id,L"");
            set(h,INFO,L"请更换搜索内容，或清空搜索框查看所有档案。");return;
        }
        auto profile=preferences.forAccount(profileId(choice));
        auto name=profile.custom()?profile.name:desktop.gitAuthor;
        auto email=profile.custom()?profile.email:desktop.gitEmail;
        auto& policy=desktop.signingPolicy;
        auto issue=signingIssue(policy,profile);
        auto title=choice==selected?L"当前    ":L"切换到    ";
        set(h,REPO_ACCOUNT_ROUTE,title+profileTitle(choice)+L"    ·    "+route(choice));
        auto identity=name.empty() || email.empty()?L"提交时填写姓名和邮箱":wide(name+" <"+email+">");
        set(h,IDENTITY_PREVIEW,(profile.custom()?L"档案署名    ":L"Git 配置    ")+identity);
        auto state=policy.value("required",false)?L"必须签名    ":profile.sign?L"默认签名    ":L"按需签名    ";
        set(h,SIGN_STATUS,!issue.empty()?wide(issue):profile.key.empty()?L"未配置 SSH 签名密钥":
            state+wide(mygh::sshsig::fingerprint(profile.key.publicKey)));
    }
    void filter(HWND h) {
        auto query=trimCommitField(text(h,QUERY));
        send(h,ITEMS,LB_RESETCONTENT);list.visible.clear();
        for(int i=0;i<=int(accounts.size());++i) {
            int index=i==int(accounts.size())?-1:i;
            auto value=profileTitle(index)+L"    "+route(index);
            if(index>=0)for(auto field:{"group","note"})value+=L"    "+wide(accounts.at(index).value(field,""));
            auto profile=preferences.forAccount(profileId(index));
            if(profile.custom())value+=L"    "+wide(profile.name+" "+profile.email);
            if(!query.empty() && FindStringOrdinal(FIND_FROMSTART,value.c_str(),-1,query.c_str(),-1,TRUE)<0)continue;
            if(index==selected)value+=L"    当前";
            list.visible.push_back(index);
            send(h,ITEMS,LB_ADDSTRING,0,LPARAM(value.c_str()));
        }
        auto current=std::find(list.visible.begin(),list.visible.end(),selected);
        if(!list.visible.empty())send(h,ITEMS,LB_SETCURSEL,current==list.visible.end()?0:int(current-list.visible.begin()));
        preview(h);
    }
    static LRESULT CALLBACK keyboard(HWND field,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
        if(w==VK_DOWN || w==VK_UP) {
            if(msg==WM_GETDLGCODE)return DefSubclassProc(field,msg,w,l)|DLGC_WANTMESSAGE;
            if(msg==WM_KEYDOWN) {
                auto list=GetDlgItem(GetParent(field),ITEMS);
                if(IsWindowVisible(list))SetFocus(list);
                return 0;
            }
        }
        return DefSubclassProc(field,msg,w,l);
    }
    static INT_PTR CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<RepositoryAccountPicker*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            styleDialog(h);self=reinterpret_cast<RepositoryAccountPicker*>(l);
            SetWindowLongPtrW(h,DWLP_USER,l);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            send(h,REPO_ACCOUNT_ROUTE,WM_SETFONT,(WPARAM)bodyFont,TRUE);
            for(int id:{REPO_LOCATION,INFO,IDENTITY_PREVIEW,SIGN_STATUS})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
            set(h,HEADING,L"切换仓库账号    ·    "+repositoryTitle(desktop.path));
            set(h,REPO_LOCATION,wide(desktop.path));
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索账号、分组、备注、代理类型或提交邮箱");
            SetWindowSubclass(GetDlgItem(h,QUERY),keyboard,4,0);
            RECT area{};GetClientRect(GetDlgItem(h,ITEMS),&area);
            send(h,ITEMS,LB_SETITEMHEIGHT,0,area.bottom/4);
            self->filter(h);
            SetFocus(GetDlgItem(h,QUERY));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_DRAWITEM && w==ITEMS) {
            drawDirectory(h,self->list,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
        if(msg!=WM_COMMAND)return FALSE;
        auto id=LOWORD(w);
        if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
        if(id==REPO_ACCOUNT_PATH){self->chooseFolder(h);return TRUE;}
        if(id==QUERY && HIWORD(w)==EN_CHANGE){self->filter(h);return TRUE;}
        if(id==ITEMS && HIWORD(w)==LBN_SELCHANGE){self->preview(h);return TRUE;}
        if(id==IDOK || (id==ITEMS && HIWORD(w)==LBN_DBLCLK)) {
            self->preview(h);
            if(IsWindowEnabled(GetDlgItem(h,IDOK)))EndDialog(h,IDOK);
            return TRUE;
        }
        return FALSE;
    }
};
void switchRepositoryAccount(HWND h) {
    if(desktop.task.valid())return;
    if(!canSwitchRepositoryAccount()) {
        set(h,STATUS,accounts.empty()?L"请先添加账号":L"请先完成或取消当前的修改提交、合并或变基操作。");return;
    }
    RepositoryAccountPicker picker;
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(REPO_ACCOUNT_DIALOG),h,RepositoryAccountPicker::window,(LPARAM)&picker)!=IDOK)return;
    if(picker.choice < -1 || picker.choice>=int(accounts.size()) || picker.owner!=profileId(picker.choice)) {
        set(h,STATUS,L"账号列表已变化，请重新选择档案。");return;
    }
    using Location=RepositoryAccountPicker::Location;
    if(picker.location==Location::Create)newWorktree(h,{},nullptr,{},desktop.treeAccount(picker.choice,true));
    else if(picker.location==Location::Existing)desktop.switchTree(h,picker.tree,false,desktop.treeAccount(picker.choice,false));
    else desktop.openAs(h,desktop.path,picker.choice);
}
