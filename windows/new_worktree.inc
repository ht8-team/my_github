// The selection is a snapshot of the originating checkout. Previews never
// write. A successful add is opened through the normal checked switch path.
bool canAddWorktree() {
    return localMode && desktop.version.is_object() && !desktop.version.value("head","").empty() &&
        !localView.merging() && localView.amendSha.empty();
}
struct TreeDialog {
    const std::string folder,owner=recentOwner();
    Json version,request,created;
    std::future<LocalResult> task;
    std::wstring initial;
    explicit TreeDialog(std::string path=desktop.path):folder(std::move(path)) {
        if(localMode && folder==desktop.path)version=desktop.version;
    }
    ULONGLONG due=0;
    bool pending=false,writing=false,error=false;
    static LRESULT CALLBACK colors(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
        auto result=DefSubclassProc(h,msg,w,l);
        if(msg==WM_CTLCOLORSTATIC && GetDlgCtrlID(HWND(l))==INFO && reinterpret_cast<TreeDialog*>(data)->error)
            SetTextColor(HDC(w),dark?RGB(255,123,114):RGB(175,34,43));
        return result;
    }
    void message(HWND h,const std::wstring& value,bool failed=false) {
        error=failed;set(h,INFO,value);
    }
    static INT_PTR draw(HWND h,WPARAM w,LPARAM l) {
        if(w!=REPO_DIVIDER && w!=REPO_BADGE)return FALSE;
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        fill(item.hDC,item.rcItem,surface);
        if(w==REPO_BADGE)glyph(item.hDC,WORKTREE_PICK,0,0,px(h,20),accent);
        else fill(item.hDC,{0,0,item.rcItem.right,1},border());
        return TRUE;
    }
};
struct WorktreeForm : TreeDialog {
    const std::string workspace=localMode?desktop.path:"";
    const bool listed=folder!=workspace;
    Json branches,branchTips,trackingTips,checkout;
    explicit WorktreeForm(std::string path):TreeDialog(std::move(path)) {
        if(!listed) {
            branches=desktop.branches;branchTips=desktop.branchTips;
            trackingTips=desktop.trackingTips;checkout=desktop.checkout;
        }
    }
    bool matchesSource() const {
        if(owner!=recentOwner() || workspace!=(localMode?desktop.path:""))return false;
        if(listed)return repoLibrary.contains(folder) && (!localMode || localView.amendSha.empty());
        return canAddWorktree() && desktop.version==version;
    }
    void fields(HWND h,bool ready) const {
        for(int id:{REPO_NAME,CLONE_TARGET,CLONE_PICK,NEW_BRANCH,TREE_BRANCHES})enabled(h,id,ready);
    }
    void readSource(HWND h) {
        fields(h,false);enabled(h,IDOK,false);
        message(h,L"正在读取来源仓库的本地分支和远程跟踪分支…");
        set(h,REPO_LOCATION,L"创建成功后才会切换工作区。");
        task=readLocalAsync(folder,{{"op","worktreeSource"},{"rememberCheckout",true}});
    }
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
    void changed(HWND h) {
        if(writing || !version.is_object())return;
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
    #include "worktree_completion.inc"
    void suggest(HWND h,std::wstring name) {
        // origin/ is part of the name of a local branch such as origin/dual.
        if(name.starts_with(L"origin/") && (hints.remoteChoice || !branchTips.contains(toUtf8(name))))name.erase(0,7);
        std::replace(name.begin(),name.end(),L'/',L'-');
        set(h,REPO_NAME,folderName(folder)+L"-"+name);
    }
    void poll(HWND h) {
        if(task.valid()) {
            if(task.wait_for(0s)!=std::future_status::ready)return;
            auto data=task.get().data;
            if(!version.is_object()) {
                if(!data.value("ok",false) || !data.contains("checkoutReference") || !matchesSource()) {
                    message(h,wide(data.value("error","无法核对来源工作树，请先打开目标仓库。")),true);
                    set(h,REPO_LOCATION,L"没有创建目录或分支。");set(h,IDCANCEL,L"关闭");return;
                }
                version=std::move(data.at("version"));checkout=std::move(data.at("checkoutReference"));
                branches=std::move(data.at("branches"));
                branchTips=std::move(data.at("branchTips"));trackingTips=std::move(data.at("trackingTips"));
                fields(h,true);changed(h);
                SendMessageW(h,WM_NEXTDLGCTL,(WPARAM)GetDlgItem(h,REPO_NAME),TRUE);
                SendMessageW(h,DM_SETDEFID,IDOK,0);return;
            }
            if(writing) {
                if(data.value("ok",false)){created=std::move(data);EndDialog(h,IDOK);return;}
                writing=false;request=nullptr;
                fields(h,true);enabled(h,IDCANCEL,true);
                set(h,IDOK,destination || listed?L"创建并切换":L"创建工作树");message(h,wide(data.value("error","创建工作树失败")),true);
                set(h,REPO_LOCATION,L"修改输入后重新核对，或取消并刷新仓库。");return;
            }
            if(!pending && request.is_object()) {
                if(!data.value("ok",false)){request=nullptr;message(h,wide(data.value("error","无法预览工作树")),true);return;}
                const auto& plan=data.at("plan");
                request["plan"]=plan;
                auto branch=wide(plan.value("branch",""));
                auto mode=plan.value("mode","");
                auto hint=mode=="new"?L"从来源提交新建分支  "+branch:
                    mode=="local"?L"检出本地分支  "+branch:L"新建本地分支并跟踪  origin/"+branch;
                auto tip=wide(plan.value("tip","").substr(0,8));
                if(reviewing())message(h,L"PR #"+wide(pull.value("number",""))+L"    ·    "+tip+
                    (plan.value("reuse",false)?L"    ·    复用本地分支  ":L"    ·    新建本地分支  ")+branch);
                else message(h,hint+L"    ·    "+tip);
                set(h,REPO_LOCATION,wide(plan.value("path","")));
                enabled(h,IDOK,!hints.open);
            }
        }
        if(!pending || hints.open || hints.composing || GetTickCount64()<due)return;
        pending=false;
        auto name=readField(h,REPO_NAME),branch=readField(h,NEW_BRANCH);
        if(branch.empty() && reviewing())branch=toUtf8(initial);
        if(branch.empty()){branch=name;std::replace(branch.begin(),branch.end(),' ','-');}
        std::string mode="new",tip=version.value("head","");
        if(reviewing()) {
            if(!matchesReview()){message(h,L"账号或 PR 仓库已变化，请重新抓取。",true);return;}
            mode="pull";tip=pull.value("sha","");
        } else if(branchTips.contains(branch) && !hints.remoteChoice) {
            mode="local";tip=branchTips.value(branch,"");
        } else if(branch.starts_with("origin/")) {
            if(!trackingTips.contains(branch)){message(h,L"未找到此远程跟踪分支，请先抓取 origin。",true);return;}
            mode="origin";tip=trackingTips.value(branch,"");branch.erase(0,7);
        }
        if(mode!="local" && !(reviewing() && branchTips.contains(branch))) {
            if(auto issue=branchNameProblem(branch,branches)){message(h,issue,true);return;}
        }
        request={{"op","addWorktree"},{"version",version},{"parent",readField(h,CLONE_TARGET)},{"name",name},
                 {"mode",mode},{"target",branch},{"expectedTip",tip}};
        if(reviewing())request["pullBase"]=pull;
        if(checkout.is_object())request["worktreeCheckout"]=checkout;
        if(listed || destination)request["separate"]=true;
        if(listed && !workspace.empty())request["protectWorkspace"]=workspace;
        task=readLocalAsync(folder,request);
    }
    void create(HWND h) {
        if(writing || hints.open || hints.composing || pending || task.valid() || !request.contains("plan") || desktop.task.valid())return;
        if(!matchesSource()) {
            enabled(h,IDOK,false);message(h,L"来源仓库或账号已变化，请重新选择。",true);return;
        }
        if(!matchesReview()){enabled(h,IDOK,false);message(h,L"账号或 PR 仓库已变化，请重新抓取。",true);return;}
        if(destination && !destination->matches()) {
            enabled(h,IDOK,false);message(h,L"账号已变化，请取消后重新选择。",true);return;
        }
        writing=true;
        fields(h,false);enabled(h,IDCANCEL,false);enabled(h,IDOK,false);
        set(h,IDOK,L"正在创建…");message(h,L"正在检出文件，完成后将切换到新目录…");
        request["confirmed"]=true;task=readLocalAsync(folder,request);
    }
};
INT_PTR CALLBACK worktreeFormProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<WorktreeForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<WorktreeForm*>(l);
        styleDialog(h);SetWindowSubclass(h,TreeDialog::colors,3,DWORD_PTR(static_cast<TreeDialog*>(form)));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{REPO_GUIDE,TREE_SOURCE,REPO_LOCATION,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,REPO_NAME,EM_SETLIMITTEXT,255);
        send(h,REPO_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 sidebar-preview");
        send(h,CLONE_TARGET,EM_SETCUEBANNER,TRUE,(LPARAM)L"选择父目录");
        auto path=wide(form->folder);
        if(!form->listed)for(const auto& tree:localView.worktrees)
            if(tree.value("current",false))path=wide(tree.value("path",""));
        set(h,TREE_SOURCE,L"来源    ·    "+path);
        std::error_code ec;
        auto parent=std::filesystem::absolute(path,ec).parent_path();
        if(!ec)set(h,CLONE_TARGET,parent.wstring());
        set(h,REPO_GUIDE,repositoryTitle(form->folder));
        if(form->listed && !form->destination) {
            set(h,IDOK,L"创建并切换");
            SetWindowTextW(h,(L"新建工作树  ·  "+repositoryTitle(form->folder)).c_str());
        } else if(form->destination) {
            auto index=form->destination->index;
            SetWindowTextW(h,L"为其他档案新建工作树");
            set(h,HEADING,L"新建独立工作树");
            set(h,REPO_GUIDE,profileTitle(index)+(index<0?std::wstring{}:L"    ·    "+routeName(accounts.at(index))));
            set(h,IDOK,L"创建并切换");
            int suffix=2;
            while(form->branchTips.contains("workspace-"+std::to_string(suffix)))++suffix;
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
        SetWindowLongPtrW(h,DWLP_USER,l);
        if(!form->reviewing())for(int id:{NEW_BRANCH,HINT_LIST})
            SetWindowSubclass(GetDlgItem(h,id),WorktreeForm::hintInput,4,DWORD_PTR(form));
        if(!SetTimer(h,1,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        if(form->listed && !form->version.is_object()){form->readSource(h);return TRUE;}
        form->changed(h);
        SetFocus(GetDlgItem(h,REPO_NAME));send(h,REPO_NAME,EM_SETSEL,0,-1);return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM && (w==HINT_TITLE || w==HINT_LIST)) {
        form->hints.draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(msg==WM_DRAWITEM)return TreeDialog::draw(h,w,l);
    if(msg==WM_LBUTTONDOWN || (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE))form->hideHints(h);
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
    if(LOWORD(w)==TREE_BRANCHES) {
        if(!form->reviewing() && form->version.is_object()) {
            SetFocus(GetDlgItem(h,NEW_BRANCH));
            if(!form->hints.open || !form->hints.search.query.empty())form->showHints(h,true);
        }
        return TRUE;
    }
    if(LOWORD(w)==NEW_BRANCH && HIWORD(w)==EN_SETFOCUS && text(h,NEW_BRANCH).empty()) {
        form->showHints(h);return TRUE;
    }
    if(HIWORD(w)==EN_CHANGE && !form->hints.inserting) {
        form->changed(h);
        if(LOWORD(w)==NEW_BRANCH) {
            form->hints.remoteChoice=false;
            form->showHints(h);
        }
        return TRUE;
    }
    return FALSE;
}
void showWorktreeForm(HWND h,WorktreeForm& form) {
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(TREE_DIALOG),h,worktreeFormProc,(LPARAM)&form);
    if(form.task.valid()){desktop.operation="discardPreview";desktop.task=std::move(form.task);desktop.controls(h);}
    if(answer==IDOK && form.created.contains("identity")) {
        if(!form.matchesSource()) {
            set(h,STATUS,L"工作树已创建，来源或账号已变化，请手动打开  "+wide(form.created.value("path","")));return;
        }
        desktop.notice=wide(form.created.value("warning",form.destination?std::string{}:
            "已创建并切换工作树    ·    "+form.created.at("identity").value("branch","")));
        appendLfsStatus(desktop.notice,form.created);
        desktop.switchTree(h,form.created,true,std::move(form.destination),form.folder);
    }
}
void newListedWorktree(HWND h,const std::string& folder) {
    if(desktop.task.valid() || !repoLibrary.contains(folder))return;
    WorktreeForm form(folder);
    if(form.listed && form.matchesSource())showWorktreeForm(h,form);
}
bool readyForNewWorktree(HWND h) {
    if(desktop.task.valid())return false;
    if(canAddWorktree())return true;
    set(h,STATUS,L"请先完成首次提交、修改提交或未完成的 Git 操作");return false;
}
void newWorktreeFromBranch(HWND h,const std::wstring& name,bool tracking) {
    if(!readyForNewWorktree(h))return;
    WorktreeForm form(desktop.path);
    const auto& tips=tracking?form.trackingTips:form.branchTips;
    if(name.empty() || (tracking && !name.starts_with(L"origin/")) || !tips.contains(toUtf8(name))) {
        set(h,STATUS,L"分支已变化，请刷新仓库后重新选择。");return;
    }
    // The two rows can have identical display text. Preserve the selected
    // source through preview, directory edits and reopening the suggestions.
    form.initial=name;
    form.hints.remoteChoice=tracking;
    showWorktreeForm(h,form);
}
void newWorktree(HWND h,std::wstring initial={},Json pull=nullptr,std::string account={},
                 std::optional<RepositoryAccountChange> destination=std::nullopt) {
    if(!readyForNewWorktree(h))return;
    WorktreeForm form(desktop.path);
    form.initial=std::move(initial);form.pull=std::move(pull);form.account=std::move(account);
    form.destination=std::move(destination);
    showWorktreeForm(h,form);
}
