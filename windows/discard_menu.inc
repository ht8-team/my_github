// The worker only receives the selected paths, not the commit checkboxes.
// Keep the final click separate from the read-only review request.
struct DiscardForm {
    std::string root=desktop.path,owner=recentOwner();
    Json query;
    std::set<std::string> visible;
    std::future<Json> preview;
    bool restore=false,all=false,aborting=false;

    void ready(HWND h,const Json& result) {
        if(!result.value("ok",false)) {
            set(h,HEADING,aborting?L"暂时无法中止合并":restore?L"暂时无法恢复":L"暂时无法丢弃变更");
            set(h,DISCARD_LIST,wide(result.value("error","无法读取文件")));
            set(h,INFO,L"没有写入文件。请关闭窗口并核对工作区。");
            set(h,IDCANCEL,L"关闭");return;
        }
        const auto& files=result.at("files");
        auto count=std::to_wstring(files.size());
        auto title=restore?L"恢复 "+count+L" 个文件的变更？":
            all?L"丢弃全部 "+count+L" 个文件的变更？":L"丢弃所选 "+count+L" 个文件的变更？";
        if(!restore && files.size()==1)title=L"丢弃这个文件的全部变更？";
        if(aborting)title=L"中止合并并还原 "+count+L" 个文件？";
        set(h,HEADING,title);
        std::wstring body;
        size_t outside=0;
        for(const auto& file:files) {
            auto name=file.value("path","");
            if(!body.empty())body+=L"\r\n";
            body+=wide(file.value("action",""))+L"   "+wide(name);
            if(file.value("staged",false))body+=L"   ·   含暂存变更";
            if(aborting)body+=file.value("conflict",false)?L"   ·   冲突":L"   ·   暂存";
            if(!aborting && !restore && !visible.contains(name)){++outside;body+=L"   [筛选外]";}
        }
        if(aborting && files.empty())body=L"文件与合并前一致，仅清理合并状态。";
        set(h,DISCARD_LIST,body);
        send(h,DISCARD_LIST,EM_SETSEL,0,0);send(h,DISCARD_LIST,EM_SCROLLCARET);
        fitReviewLines(h,DISCARD_LIST);
        if(text(h,DISCARD_LIST)!=body) {
            set(h,INFO,L"无法完整显示路径，请减少选中的文件后重试。");return;
        }
        auto info=restore?std::wstring(L"工作区和暂存区将回到丢弃前的状态。遇到新编辑会停止。\r\n恢复成功后，会删除这条本机加密记录。"):
            std::wstring(L"按整份文件处理，包括未勾选和已暂存的变更。\r\n在同一分支和提交下，选「仓库 → 恢复上次丢弃」可找回。");
        if(outside)info=L"含 "+std::to_wstring(outside)+L" 个筛选外文件。"+info;
        if(aborting)info=files.empty()?L"当前分支不移动，不创建提交。":
            L"将放弃以上文件的合并结果，其他文件保留。\r\n可用「仓库 → 恢复上次丢弃」找回文件和暂存内容，\r\n但不会重新启动合并。";
        set(h,INFO,info);
        query["review"]=result.at("review");
        enabled(h,IDOK,true);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto form=reinterpret_cast<DiscardForm*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            form=reinterpret_cast<DiscardForm*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            send(h,DISCARD_SCOPE,WM_SETFONT,(WPARAM)compactFont,TRUE);
            send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
            send(h,DISCARD_LIST,WM_SETFONT,(WPARAM)mono,TRUE);
            SetWindowTextW(h,form->restore?L"恢复上次丢弃":form->all?L"确认丢弃全部变更":L"确认丢弃变更");
            set(h,HEADING,form->restore?L"正在读取本机恢复记录…":L"正在核对选中文件…");
            set(h,DISCARD_SCOPE,repositoryTitle(form->root)+L"   /   "+wide(desktop.version.value("branch","")));
            set(h,IDOK,form->restore?L"恢复变更":form->all?L"丢弃全部变更":L"丢弃变更");
            enabled(h,IDOK,false);
            if(form->aborting) {
                SetWindowTextW(h,L"确认中止合并");
                set(h,HEADING,L"正在检查合并涉及的文件…");
                set(h,DISCARD_SCOPE,wide(form->query.value("mergeHead","").substr(0,8))+L"   →   "+
                    wide(desktop.version.value("branch",""))+L"    ·    还原至 "+wide(desktop.version.value("head","").substr(0,8)));
                set(h,IDOK,L"中止合并");
            }
            if(!SetTimer(h,17,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
            form->preview=std::async(std::launch::async,[root=form->root,q=form->query]{return mygh::local(root,q);});
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(!form)return FALSE;
        if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
        if(msg==WM_TIMER && w==17 && form->preview.valid() && form->preview.wait_for(0s)==std::future_status::ready) {
            KillTimer(h,17);form->ready(h,form->preview.get());return TRUE;
        }
        if(msg==WM_COMMAND && LOWORD(w)==IDOK) {
            if(form->query.contains("review") && IsWindowEnabled(GetDlgItem(h,IDOK)))EndDialog(h,IDOK);
            return TRUE;
        }
        if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg==WM_DESTROY){KillTimer(h,17);CloneForm::discard(form->preview);return TRUE;}
        return FALSE;
    }
};
std::string recoveryFolder() {
#ifdef MYGH_SCREEN_FIXTURE
    return utfPath(std::filesystem::absolute(L"fixture-recovery"));
#else
    return utfPath(vault::root().parent_path()/L"recovery");
#endif
}
void discardCommand(HWND h,int id) {
    if(localView.merging() || localView.detached || !fileList(ITEMS) || desktop.busy())return;
    DiscardForm form;
    form.restore=id==DISCARD_RESTORE;form.all=id==DISCARD_ALL;
    std::vector<std::string> paths;
    std::set<std::string> seen;
    for(int i:changeList.indices)form.visible.insert(rows.at(i).value("path",""));
    if(form.all) {
        for(const auto& row:rows) {
            auto name=row.value("path","");
            if(seen.insert(name).second)paths.push_back(name);
        }
    } else if(!form.restore) {
        if(changeList.multiple()) {
            auto batch=FileBatch::current();
            if(!batch.canCopy)return;
            for(auto& file:batch.targets)paths.push_back(file.gitPath());
        } else {
            auto file=fileTarget(ITEMS,int(send(h,ITEMS,LB_GETCURSEL)));
            if(!file.valid())return;
            paths.push_back(file.gitPath());
        }
    }
    if(!form.restore && paths.empty())return;
    form.query={{"op","previewFiles"},{"version",desktop.version},{"paths",paths},{"owner",form.owner},
        {"recovery",recoveryFolder()},{"restore",form.restore},{"all",form.all}};
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(DISCARD_DIALOG),h,DiscardForm::proc,(LPARAM)&form)!=IDOK)return;
    if(!fileList(ITEMS) || desktop.task.valid() || form.root!=desktop.path || form.owner!=recentOwner() ||
       form.query.at("version")!=desktop.version) {
        set(h,STATUS,L"工作区正在变化，请重新核对文件");return;
    }
    form.query["op"]="changeFiles";form.query["confirmed"]=true;
    desktop.start(h,std::move(form.query));
}
HMENU backgroundFileMenu() {
    auto menu=CreatePopupMenu();
    if(localView.merging()) {
        auto flags=MF_STRING|(localView.canContinue()?MF_ENABLED:MF_GRAYED);
        AppendMenuW(menu,flags,MERGE_OVERVIEW,L"合并详情…");
        AppendMenuW(menu,flags,MERGE_ABORT,L"中止合并…");return menu;
    }
    if(localView.detached) {
        AppendMenuW(menu,MF_STRING,BRANCH_PICK,L"选择分支…\tCtrl+B");return menu;
    }
    AppendMenuW(menu,MF_STRING|(rows.empty()?MF_GRAYED:MF_ENABLED),DISCARD_ALL,L"丢弃全部变更…");
    AppendMenuW(menu,MF_STRING|(rows.empty() || desktop.version.value("head","").empty()?MF_GRAYED:MF_ENABLED),
        STASH_SAVE,L"搁置全部更改…");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,DISCARD_RESTORE,L"恢复上次丢弃…");
    return menu;
}
