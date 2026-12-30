bool canRenameTree(const Json& row) {
    return localMode && row.contains("identity") && !row.value("main",true) && !row.value("locked",true) &&
        !localView.merging() && localView.amendSha.empty();
}
// Resolve the spelling registered by this account before the directory moves.
// Renaming a checkout does not change which repository is most recent.
std::string registeredTreePath(const Json& row) {
    if(row.value("current",false))return desktop.path;
    auto path=row.value("path","");
    for(const auto& saved:repoLibrary.paths) {
        std::error_code ec;
        auto src=std::filesystem::absolute(wide(saved),ec);
        if(!ec && !_wcsicmp(src.lexically_normal().c_str(),wide(path).c_str()))return saved;
    }
    return path;
}
struct RenameTreeForm : WorktreeForm {
    Json row;
    std::string owner=recentOwner(),old;
    bool conflict(const std::string& target) const {
        for(const auto& saved:repoLibrary.paths) {
            std::error_code ec;
            auto dest=std::filesystem::absolute(wide(saved),ec);
            if(!ec && !_wcsicmp(dest.lexically_normal().c_str(),wide(target).c_str()))return true;
        }
        auto key=owner+"|"+target;
        for(const auto& [id,draft]:desktop.messages)if(id.first==key)return true;
        return false;
    }
    void edit(HWND h) {
        if(writing)return;
        request=nullptr;enabled(h,IDOK,false);
        auto name=text(h,REPO_NAME);
        pending=!name.empty() && name!=initial;
        due=GetTickCount64()+140;
        set(h,REPO_LOCATION,wide(row.value("path","")));
        message(h,pending?L"正在核对目录和分支…":L"仅更改文件夹名称。分支、文件和暂存内容会保留。");
    }
    void advance(HWND h) {
        if(task.valid()) {
            if(task.wait_for(0s)!=std::future_status::ready)return;
            auto result=task.get().data;
            if(writing) {
                if(result.value("ok",false)){created=std::move(result);EndDialog(h,IDOK);return;}
                writing=false;enabled(h,REPO_NAME,true);enabled(h,IDCANCEL,true);set(h,IDOK,L"重命名");
            }
            if(request.is_object() && !pending) {
                if(!result.contains("plan")) {
                    message(h,wide(result.value("error","请重新核对目录")),true);request=nullptr;return;
                }
                request["plan"]=result.at("plan");
                auto target=result.at("plan").value("path","");
                set(h,REPO_LOCATION,wide(target));
                if(conflict(target)) {
                    message(h,L"新路径已有仓库记录或提交草稿，请换一个名称。",true);request=nullptr;return;
                }
                message(h,L"将重命名「"+initial+L"」。分支、文件和暂存内容会保留。");
                enabled(h,IDOK,true);
            }
        }
        if(!pending || GetTickCount64()<due)return;
        pending=false;
        request={{"op","renameWorktree"},{"version",version},{"tree",row.at("identity")},{"name",readField(h,REPO_NAME)}};
        task=readLocalAsync(folder,request);
    }
    void submit(HWND h) {
        if(writing || pending || task.valid() || !request.contains("plan"))return;
        if(owner!=recentOwner() || desktop.task.valid() || desktop.path!=folder || desktop.version!=version ||
           !canRenameTree(row) || conflict(request.at("plan").value("path",""))) {
            enabled(h,IDOK,false);message(h,L"账号或工作树已变化，请重新打开列表。",true);return;
        }
        writing=true;request["confirmed"]=true;
        for(int id:{REPO_NAME,IDOK,IDCANCEL})enabled(h,id,false);
        set(h,IDOK,L"正在改名…");task=readLocalAsync(folder,request);
    }
};
INT_PTR CALLBACK renameTreeProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<RenameTreeForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<RenameTreeForm*>(l);
        styleDialog(h);SetWindowSubclass(h,WorktreeForm::colors,3,DWORD_PTR(static_cast<WorktreeForm*>(form)));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{REPO_GUIDE,REPO_LOCATION,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        auto& key=form->row.at("identity");
        auto branch=key.value("branch","");
        set(h,REPO_GUIDE,branch.empty()?L"分离 HEAD  "+wide(key.value("head","").substr(0,8)):wide(branch));
        send(h,REPO_NAME,EM_SETLIMITTEXT,255);set(h,REPO_NAME,form->initial);
        SetWindowLongPtrW(h,DWLP_USER,l);form->edit(h);
        if(!SetTimer(h,1,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        SetFocus(GetDlgItem(h,REPO_NAME));send(h,REPO_NAME,EM_SETSEL,0,-1);return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM)return worktreeFormProc(h,msg,w,l);
    if(msg==WM_TIMER && w==1){form->advance(h);return TRUE;}
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        if(!form->writing)EndDialog(h,IDCANCEL);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK){form->submit(h);return TRUE;}
    if(msg==WM_COMMAND && LOWORD(w)==REPO_NAME && HIWORD(w)==EN_CHANGE){form->edit(h);return TRUE;}
    return FALSE;
}
void renameTree(HWND h,Json row) {
    if(!canRenameTree(row) || desktop.task.valid())return;
    RenameTreeForm form;
    form.row=row;form.old=registeredTreePath(row);form.initial=folderName(row.value("path",""));
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(TREE_RENAME_DIALOG),h,renameTreeProc,(LPARAM)&form);
    if(form.task.valid()){desktop.operation="discardPreview";desktop.task=std::move(form.task);desktop.controls(h);}
    if(answer!=IDOK || !form.created.contains("identity"))return;
    auto target=form.created.value("path","");
    auto from=form.owner+"|"+form.old,to=form.owner+"|"+target;
    for(auto it=desktop.messages.begin();it!=desktop.messages.end();) {
        if(it->first.first!=from){++it;continue;}
        auto node=desktop.messages.extract(it++);node.key().first=to;desktop.messages.insert(std::move(node));
    }
    if(desktop.draftKey.first==from)desktop.draftKey.first=to;
    bool saved=editLibrary(h,[&](auto& list){list.renameCheckout(form.old,target);});
    desktop.notice=saved?L"工作树已重命名为 "+folderName(target):L"工作树已重命名，但未能更新本机仓库列表，请重新定位目录";
    if(row.at("current")==true) {
        desktop.path=target;
        if(desktop.checkout.is_object())desktop.checkout["path"]=target;
#ifndef MYGH_SCREEN_FIXTURE
        if(saved && repoLibrary.lastOpened(target))rememberAccount(h,selected,desktop.checkout);
#endif
    }
    desktop.start(h,{{"op",localLog?"history":"changes"}});
}
