void repositoryCommand(HWND,int,std::string);
bool repositoryDivider(WPARAM,LPARAM);
struct LocalFolder {
    std::string original,path,kind;
    std::future<Json> inspection;
    std::optional<CloneRecovery> recovery;
    unsigned revision=0,running=0;
    bool dropped=false;
    ULONGLONG due=0;
    bool repair() const {return !original.empty();}
    static std::string normalize(std::wstring input) {
        auto begin=input.find_first_not_of(L" \t\r\n");
        if(begin==input.npos)return {};
        input=input.substr(begin,input.find_last_not_of(L" \t\r\n")-begin+1);
        if(input.size()>=2 && input.front()==L'"' && input.back()==L'"')input=input.substr(1,input.size()-2);
        auto folder=std::filesystem::path(input).lexically_normal();
        if(!folder.is_absolute() || input.find(L'"')!=input.npos)return {};
        if(!folder.has_filename() && folder.has_relative_path())folder=folder.parent_path();
        auto value=folder.wstring();
        for(const auto& entry:repoLibrary.paths)
            if(CompareStringOrdinal(value.c_str(),-1,wide(entry).c_str(),-1,TRUE)==CSTR_EQUAL)return entry;
        return toUtf8(value);
    }
    void changed(HWND h) {
        dropped=false;
        ++revision;kind.clear();due=0;
        enabled(h,IDOK,false);set(h,IDOK,repair()?L"重新定位":L"添加仓库");
        auto value=text(h,LIB_PATH);
        path=normalize(value);
        if(path.empty()) {
            set(h,INFO,value.empty()?L"选择包含 Git 仓库的文件夹，或粘贴完整路径。":L"请填写完整的本地文件夹路径。");
        } else if(repair() && path!=original && repoLibrary.contains(path)) {
            set(h,INFO,L"此路径已在仓库列表中。请选择移动后的仓库目录。");
        } else {
            due=GetTickCount64()+180;
            set(h,INFO,L"正在检查本地路径…");
        }
    }
    void poll(HWND h) {
        if(inspection.valid()) {
            if(inspection.wait_for(0s)!=std::future_status::ready)return;
            auto result=inspection.get();
            if(running==revision) {
                kind=result.value("kind","error");
                if(dropped && kind=="worktree") {
                    auto root=normalize(wide(result.at("root").get<std::string>()));
                    if(root.empty())kind="invalid";
                    else if(repoLibrary.contains(root)) {
                        path=std::move(root);EndDialog(h,IDOK);return;
                    } else if(root!=path) {
                        set(h,LIB_PATH,wide(root));return;
                    }
                }
                bool existing=repoLibrary.contains(path);
                bool init=kind=="plain" && !repair() && !existing;
                enabled(h,IDOK,kind=="worktree" || init);
                if(kind=="worktree") {
                    set(h,IDOK,repair() && path!=original?L"重新定位":existing?L"打开仓库":L"添加仓库");
                    set(h,INFO,repair() && path!=original?L"将用此工作区更新原记录并保留别名。请确认是同一个仓库。":
                        existing?L"此仓库已在列表中，可以直接打开。":L"已找到 Git 工作区。添加到当前账号后即可打开。");
                } else if(init) {
                    set(h,IDOK,L"初始化…");
                    set(h,INFO,L"这是普通文件夹。可在此初始化 Git 仓库，现有文件会保留。");
                } else if(kind=="nested")set(h,INFO,L"此目录位于另一个仓库内，请选择仓库的根目录。");
                else if(kind=="unsafe")set(h,INFO,L"Git 无法确认此目录的所有权。请核对所有者，应用不会修改 Git 信任设置。");
                else if(kind=="bare")set(h,INFO,L"裸仓库没有工作区。请选择含工作区的 Git 仓库。");
                else if(kind=="invalid")set(h,INFO,L"此目录不是有效的工作区根目录，请检查 .git 和仓库路径。");
                else if(kind=="error")set(h,INFO,wide(result.value("error","无法检查目录")));
                else if(repair())set(h,INFO,L"在此路径找不到仓库。请检查磁盘连接，或选择移动后的目录。");
                else if(existing)set(h,INFO,L"列表中的仓库已不可用。请从仓库列表打开并重新定位。");
                else set(h,INFO,L"找不到此文件夹，请检查路径或访问权限。");
            }
        }
        if(!due || GetTickCount64()<due)return;
        running=revision;due=0;
        inspection=std::async(std::launch::async,[folder=path,drop=dropped]{
            return mygh::local(folder,{{"op",drop?"droppedFolder":"inspectRepository"}});
        });
    }
};
INT_PTR CALLBACK localFolderProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<LocalFolder*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<LocalFolder*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        send(h,LIB_TITLE,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,LIB_PATH,EM_SETCUEBANNER,TRUE,(LPARAM)L"仓库路径");
        if(form->repair()) {
            form->recovery=CloneRecovery::capture(form->original);
            if(form->recovery) {
                send(h,LIB_REMOTE,WM_SETFONT,(WPARAM)smallFont,TRUE);
                set(h,LIB_REMOTE,L"GitHub    ·    "+wide(form->recovery->repo));
                ShowWindow(GetDlgItem(h,LIB_RECLONE),SW_SHOWNA);
                enabled(h,LIB_RECLONE,!fetching.job);
            }
            set(h,LIB_TITLE,L"找不到 “"+repositoryTitle(form->original)+L"”");
            set(h,HEADING,L"上次位置    "+wide(form->original));
            form->path=form->original;
        }
        bool dropped=form->dropped;
        set(h,LIB_PATH,wide(form->path));form->changed(h);
        if(dropped && form->due){form->dropped=true;form->due=GetTickCount64();}
        if(!SetTimer(h,14,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        SetFocus(GetDlgItem(h,LIB_PATH));send(h,LIB_PATH,EM_SETSEL,0,-1);return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg==WM_DESTROY){KillTimer(h,14);CloneForm::discard(form->inspection);return TRUE;}
    if(msg==WM_TIMER && w==14) {
        if(form->recovery)enabled(h,LIB_RECLONE,!fetching.job);
        form->poll(h);return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==LIB_PATH && HIWORD(w)==EN_CHANGE){form->changed(h);return TRUE;}
    if(id==LIB_BROWSE) {
        auto folder=chooseDirectory(h,L"选择仓库根目录");
        if(!folder.empty())set(h,LIB_PATH,folder);
        return TRUE;
    }
    if(id==LIB_RECLONE && form->recovery) {
        if(fetching.job)set(h,INFO,L"请等当前抓取结束后再重新克隆。");
        else if(!form->recovery->matches(repoLibrary,form->original))set(h,INFO,L"账号或仓库记录已变化，请重新选择。");
        else EndDialog(h,LIB_RECLONE);
        return TRUE;
    }
    if(id==LIB_RETRY && form->repair()) {
        set(h,LIB_PATH,wide(form->original));form->changed(h);form->due=GetTickCount64();return TRUE;
    }
    if(id==IDOK) {
        if(!IsWindowEnabled(GetDlgItem(h,IDOK)) || form->path.empty())return TRUE;
        if(form->kind=="plain") {
            if(form->repair() || repoLibrary.contains(form->path))return TRUE;
            auto question=wide(form->path)+L"\n\n在此初始化 "+wide(gitSettings().branch)+L" 分支？已有文件会保留，不会自动暂存、提交或上传。";
            if(MessageBoxW(h,question.c_str(),L"初始化本地仓库",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return TRUE;
        } else if(form->kind!="worktree")return TRUE;
    } else if(id!=IDCANCEL && !(id==LIB_REMOVE && form->repair()))return FALSE;
    EndDialog(h,id);return TRUE;
}
