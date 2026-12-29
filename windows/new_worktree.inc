// The selection is a snapshot of the originating checkout. Previews never
// write. A successful add is opened through the normal checked switch path.
bool canAddWorktree() {
    return localMode && desktop.version.is_object() && !desktop.version.value("head","").empty() &&
        !localView.merging() && localView.amendSha.empty();
}
struct WorktreeForm {
    std::string folder=desktop.path;
    Json version=desktop.version,request,created;
    std::future<LocalResult> task;
    std::wstring initial;
    Json pull;
    std::string account;
    std::optional<RepositoryAccountChange> destination;
    bool reviewing() const {return pull.is_object();}
    bool matchesReview() const {
        if(!reviewing())return true;
        return account==(selected<0?std::string{}:accounts.at(selected).value("id","")) &&
            desktop.origin.value("repo","")==pull.value("repo","") &&
            desktop.forkParent()==(pull.contains("parent")?pull.at("parent"):Json(nullptr));
    }
    ULONGLONG due=0;
    bool pending=false,writing=false,error=false;
    static LRESULT CALLBACK colors(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto result=DefSubclassProc(h,msg,w,l);
        if(msg==WM_CTLCOLORSTATIC && GetDlgCtrlID(HWND(l))==INFO && reinterpret_cast<WorktreeForm*>(data)->error)
            SetTextColor(HDC(w),dark?RGB(255,123,114):RGB(175,34,43));
        return result;
    }
    void message(HWND h,const std::wstring& value,bool failed=false) {
        error=failed;set(h,INFO,value);
    }
    void changed(HWND h) {
        if(writing)return;
        enabled(h,IDOK,false);request=nullptr;
        auto name=text(h,REPO_NAME);
        std::replace(name.begin(),name.end(),L' ',L'-');
        if(reviewing())name=initial;
        send(h,NEW_BRANCH,EM_SETCUEBANNER,TRUE,(LPARAM)(name.empty()?L"默认使用工作树名称":name.c_str()));
        pending=!text(h,REPO_NAME).empty();
        due=GetTickCount64()+140;
        message(h,pending?L"正在核对分支和目录…":reviewing()?L"请填写工作树名称。":L"填写工作树名称，或先选择已有分支。");
        set(h,REPO_LOCATION,L"原目录的文件、暂存区和提交草稿会保留。");
    }
    void choose(HWND h) {
        if(reviewing())return;
        auto menu=CreatePopupMenu();
        std::vector<std::wstring> names;
        auto query=ChangeList::fold(text(h,NEW_BRANCH));
        for(auto* tips:{&desktop.branchTips,&desktop.trackingTips}) {
            bool first=true;
            for(const auto& [name,id]:tips->items()) {
                auto title=wide(name);
                if(!query.empty() && ChangeList::fold(title).find(query)==std::wstring::npos)continue;
                if(first && !names.empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
                first=false;names.push_back(title);
                title=menuText(std::move(title));
                title+=L"\t"+wide(id.get<std::string>().substr(0,8));
                AppendMenuW(menu,MF_STRING,names.size(),title.c_str());
                if(names.size()>=50)break;
            }
            if(names.size()>=50)break;
        }
        if(names.empty() || names.size()==50)AppendMenuW(menu,MF_GRAYED,0,names.empty()?L"没有匹配分支，试试清空输入":L"输入更多字符以缩小范围");
        int index=popup(h,TREE_BRANCHES,menu);
        if(index>0 && size_t(index)<=names.size()) {
            set(h,NEW_BRANCH,names[index-1]);
            if(text(h,REPO_NAME).empty())suggest(h,names[index-1]);
        }
    }
    void suggest(HWND h,std::wstring name) {
        if(name.starts_with(L"origin/"))name.erase(0,7);
        std::replace(name.begin(),name.end(),L'/',L'-');
        set(h,REPO_NAME,folderName(folder)+L"-"+name);
    }
    void poll(HWND h) {
        if(task.valid()) {
            if(task.wait_for(0s)!=std::future_status::ready)return;
            auto data=task.get().data;
            if(writing) {
                if(data.value("ok",false)){created=std::move(data);EndDialog(h,IDOK);return;}
                writing=false;request=nullptr;
                for(int id:{REPO_NAME,CLONE_TARGET,CLONE_PICK,NEW_BRANCH,TREE_BRANCHES,IDCANCEL})enabled(h,id,true);
                set(h,IDOK,destination?L"创建并切换":L"创建工作树");message(h,wide(data.value("error","创建工作树失败")),true);
                set(h,REPO_LOCATION,L"修改输入后重新核对，或取消并刷新仓库。");return;
            }
            if(!pending && request.is_object()) {
                if(!data.value("ok",false)){request=nullptr;message(h,wide(data.value("error","无法预览工作树")),true);return;}
                const auto& plan=data.at("plan");
                request["plan"]=plan;
                auto branch=wide(plan.value("branch",""));
                auto mode=plan.value("mode","");
                auto hint=mode=="new"?L"从当前提交新建分支  "+branch:
                    mode=="local"?L"检出本地分支  "+branch:L"新建本地分支并跟踪  origin/"+branch;
                auto tip=wide(plan.value("tip","").substr(0,8));
                if(reviewing())message(h,L"PR #"+wide(pull.value("number",""))+L"    ·    "+tip+
                    (plan.value("reuse",false)?L"    ·    复用本地分支  ":L"    ·    新建本地分支  ")+branch);
                else message(h,hint+L"    ·    "+tip);
                set(h,REPO_LOCATION,wide(plan.value("path","")));
                enabled(h,IDOK,true);
            }
        }
        if(!pending || GetTickCount64()<due)return;
        pending=false;
        auto name=readField(h,REPO_NAME),branch=readField(h,NEW_BRANCH);
        if(branch.empty() && reviewing())branch=toUtf8(initial);
        if(branch.empty()){branch=name;std::replace(branch.begin(),branch.end(),' ','-');}
        std::string mode="new",tip=version.value("head","");
        if(reviewing()) {
            if(!matchesReview()){message(h,L"账号或 PR 仓库已变化，请重新抓取。",true);return;}
            mode="pull";tip=pull.value("sha","");
        } else if(desktop.branchTips.contains(branch)) {
            mode="local";tip=desktop.branchTips.value(branch,"");
        } else if(branch.starts_with("origin/")) {
            if(!desktop.trackingTips.contains(branch)){message(h,L"未找到此远程跟踪分支，请先抓取 origin。",true);return;}
            mode="origin";tip=desktop.trackingTips.value(branch,"");branch.erase(0,7);
        }
        if(mode!="local" && !(reviewing() && desktop.branchTips.contains(branch))) {
            if(auto issue=branchNameProblem(branch)){message(h,issue,true);return;}
        }
        request={{"op","addWorktree"},{"version",version},{"parent",readField(h,CLONE_TARGET)},{"name",name},
                 {"mode",mode},{"target",branch},{"expectedTip",tip}};
        if(reviewing())request["pullBase"]=pull;
        if(destination)request["separate"]=true;
        task=readLocalAsync(folder,request);
    }
    void create(HWND h) {
        if(writing || pending || task.valid() || !request.contains("plan") || desktop.task.valid() ||
           desktop.path!=folder || desktop.version!=version || !canAddWorktree())return;
        if(!matchesReview()){enabled(h,IDOK,false);message(h,L"账号或 PR 仓库已变化，请重新抓取。",true);return;}
        if(destination && !destination->matches()) {
            enabled(h,IDOK,false);message(h,L"账号已变化，请取消后重新选择。",true);return;
        }
        writing=true;
        for(int id:{REPO_NAME,CLONE_TARGET,CLONE_PICK,NEW_BRANCH,TREE_BRANCHES,IDCANCEL,IDOK})enabled(h,id,false);
        set(h,IDOK,L"正在创建…");message(h,L"正在检出文件，完成后将切换到新目录…");
        request["confirmed"]=true;task=readLocalAsync(folder,request);
    }
};
INT_PTR CALLBACK worktreeFormProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<WorktreeForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<WorktreeForm*>(l);
        styleDialog(h);SetWindowSubclass(h,WorktreeForm::colors,3,DWORD_PTR(form));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{REPO_GUIDE,REPO_LOCATION,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,REPO_NAME,EM_SETLIMITTEXT,255);
        send(h,REPO_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 sidebar-preview");
        send(h,CLONE_TARGET,EM_SETCUEBANNER,TRUE,(LPARAM)L"选择父目录");
        auto path=wide(form->folder);
        for(const auto& tree:localView.worktrees)if(tree.value("current",false))path=wide(tree.value("path",""));
        std::error_code ec;
        auto parent=std::filesystem::absolute(path,ec).parent_path();
        if(!ec)set(h,CLONE_TARGET,parent.wstring());
        set(h,REPO_GUIDE,folderName(form->folder));
        if(form->destination) {
            auto index=form->destination->index;
            SetWindowTextW(h,L"为其他档案新建工作树");
            set(h,HEADING,L"新建独立工作树");
            set(h,REPO_GUIDE,profileTitle(index)+(index<0?std::wstring{}:L"    ·    "+routeName(accounts.at(index))));
            set(h,IDOK,L"创建并切换");
            int suffix=2;
            while(desktop.branchTips.contains("workspace-"+std::to_string(suffix)))++suffix;
            auto branch=L"workspace-"+std::to_wstring(suffix);
            form->suggest(h,branch);set(h,NEW_BRANCH,branch);
        } else if(form->reviewing()) {
            auto number=wide(form->pull.value("number",""));
            auto& source=form->pull.contains("parent")?form->pull.at("parent"):form->pull;
            SetWindowTextW(h,L"在新工作树中检出拉取请求");
            set(h,HEADING,L"检出 PR #"+number);
            set(h,REPO_GUIDE,wide(source.value("repo","")));
            set(h,REPO_NAME,folderName(form->folder)+(form->pull.contains("parent")?L"-upstream-":L"-")+number);
            set(h,NEW_BRANCH,form->initial);
            ShowWindow(GetDlgItem(h,TREE_BRANCHES),SW_HIDE);
            RECT field{},full{};
            GetWindowRect(GetDlgItem(h,NEW_BRANCH),&field);GetWindowRect(GetDlgItem(h,REPO_NAME),&full);
            SetWindowPos(GetDlgItem(h,NEW_BRANCH),nullptr,0,0,full.right-full.left,field.bottom-field.top,
                         SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        } else if(!form->initial.empty()){form->suggest(h,form->initial);set(h,NEW_BRANCH,form->initial);}
        SetWindowLongPtrW(h,DWLP_USER,l);form->changed(h);
        if(!SetTimer(h,1,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        SetFocus(GetDlgItem(h,REPO_NAME));send(h,REPO_NAME,EM_SETSEL,0,-1);return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM && (w==REPO_DIVIDER || w==REPO_BADGE)) {
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        fill(item.hDC,item.rcItem,surface);
        if(w==REPO_BADGE)glyph(item.hDC,WORKTREE_PICK,0,0,px(h,20),accent);
        else fill(item.hDC,{0,0,item.rcItem.right,1},border());
        return TRUE;
    }
    if(msg==WM_TIMER && w==1){form->poll(h);return TRUE;}
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        if(!form->writing)EndDialog(h,IDCANCEL);
        return TRUE;
    }
    if(msg!=WM_COMMAND || form->writing)return FALSE;
    if(LOWORD(w)==IDOK){form->create(h);return TRUE;}
    if(LOWORD(w)==CLONE_PICK) {
        auto dir=chooseDirectory(h,L"选择存放工作树的父目录");
        if(!dir.empty())set(h,CLONE_TARGET,dir);
        return TRUE;
    }
    if(LOWORD(w)==TREE_BRANCHES){form->choose(h);return TRUE;}
    if(HIWORD(w)==EN_CHANGE){form->changed(h);return TRUE;}
    return FALSE;
}
void newWorktree(HWND h,std::wstring initial={},Json pull=nullptr,std::string account={},
                 std::optional<RepositoryAccountChange> destination=std::nullopt) {
    if(desktop.task.valid())return;
    if(!canAddWorktree()){set(h,STATUS,L"请先完成首次提交、修改提交或未完成的 Git 操作");return;}
    WorktreeForm form;form.initial=std::move(initial);form.pull=std::move(pull);form.account=std::move(account);
    form.destination=std::move(destination);
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(TREE_DIALOG),h,worktreeFormProc,(LPARAM)&form);
    if(form.task.valid()){desktop.operation="discardPreview";desktop.task=std::move(form.task);desktop.controls(h);}
    if(answer==IDOK && form.created.contains("identity")) {
        desktop.notice=wide(form.created.value("warning",form.destination?std::string{}:
            "已创建并切换工作树    ·    "+form.created.at("identity").value("branch","")));
        appendLfsStatus(desktop.notice,form.created);
        desktop.switchTree(h,form.created,true,std::move(form.destination));
    }
}
