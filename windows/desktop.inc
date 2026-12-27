INT_PTR CALLBACK confirmCommit(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        SetWindowLongPtrW(h,DWLP_USER,l);
        const auto& q=*reinterpret_cast<Json*>(l);
        set(h,HEADING,wide(q.at("version").value("branch",""))+L"    ·    "+std::to_wstring(q.value("count",0))+L" 项已暂存");
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        auto note=wide(q.value("message",""))+L"\r\n\r\n";
        for(const auto& row:rows)if(row.value("staged",false))note+=wide(row.value("path",""))+L"\r\n";
        set(h,BODY_INPUT,note);
        set(h,AUTHOR_NAME,wide(q.value("author","")));
        set(h,AUTHOR_EMAIL,wide(q.value("email","")));
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK) {
        auto& q=*reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
        if(text(h,AUTHOR_NAME).empty() || text(h,AUTHOR_EMAIL).find(L'@')==std::wstring::npos) {
            set(h,INFO,L"请核对提交姓名和邮箱。它们将随提交一起保存。");return TRUE;
        }
        q["author"]=readField(h,AUTHOR_NAME);q["email"]=readField(h,AUTHOR_EMAIL);
        EndDialog(h,IDOK);return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    return FALSE;
}
// One background Git operation at a time. Coalesce file selections while a
// preview is running, and never send the selected account to the local API.
struct Desktop {
    std::string path,pendingPath,operation,author,email;
    std::vector<std::string> recent;
    Json version,branches=Json::array();
    int staged=0,cursor=0,deferred=0;
    bool previewQueued=false;
    std::future<Json> task;
    bool busy() const {return task.valid() && operation!="diff";}
    void controls(HWND h) {
        bool ready=!busy();
        for(int id:{LOCAL_CHANGES,LOCAL_HISTORY,LOCAL_SUMMARY,LOCAL_BODY,REPOSITORY,ACCOUNTS,RELOAD,LOCAL_OPEN})
            enabled(h,id,ready);
        enabled(h,BRANCH_PICK,ready && !branches.empty());
        enabled(h,LOCAL_STAGE,ready && !rows.empty() && !localLog && !task.valid());
        enabled(h,LOCAL_COMMIT,ready && staged && !task.valid() &&
            text(h,LOCAL_SUMMARY).find_first_not_of(L" \t\r\n")!=std::wstring::npos);
    }
    void start(HWND h,Json request) {
        operation=request.at("op").get<std::string>();
        if(operation!="diff")set(h,STATUS,L"正在读取本地仓库…");
        task=std::async(std::launch::async,[folder=pendingPath.empty()?path:pendingPath,q=std::move(request)]{
            return mygh::local(folder,q);
        });
        controls(h);
    }
    void preview(HWND h) {
        if(task.valid()){previewQueued=true;return;}
        auto i=send(h,ITEMS,LB_GETCURSEL);
        if(i<0 || size_t(i)>=rows.size())return;
        cursor=int(i);
        auto q=rows.at(i);
        patchView.load(h,"");
        set(h,HEADING,wide(q.value("title","")));
        set(h,LOCAL_STAGE,q.value("staged",false)?L"取消暂存":L"暂存文件");
        q["op"]="diff";
        start(h,std::move(q));
    }
    void render(HWND h,const Json& result,bool log) {
        if(!localMode)remember(h);
        patchView.load(h,"");
        localMode=true;localLog=log;
        reset(h);
        version=result.at("version");
        if(!log) {
            branches=result.at("branches");staged=result.value("staged",0);
            author=result.value("author","");email=result.value("email","");
        }
        rows=result.at("rows");
        auto folder=wide(path);
        set(h,REPOSITORY,folder.substr(folder.find_last_of(L"\\/")+1));
        set(h,BRANCH_PICK,wide(version.value("branch","")));
        set(h,RELOAD,L"本地状态");
        set(h,ACCOUNTS,selected<0?L"登录与设置":wide(display(accounts.at(selected))));
        set(h,LOCAL_CHANGES,L"变更  "+std::to_wstring(log?changeCount:rows.size()));
        if(!log)changeCount=rows.size();
        set(h,LOCAL_COMMIT,L"提交到 "+wide(version.value("branch","")));
        set(h,STATUS,(log?L"最近 "+std::to_wstring(rows.size())+L" 次提交":L"已暂存 "+std::to_wstring(staged)+L" 项")+L"    ·    "+folder);
        for(const auto& row:rows)send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)wide(row.value("title","")).c_str());
        if(!rows.empty()) {
            send(h,ITEMS,LB_SETCURSEL,std::min(cursor,int(rows.size()-1)));
            preview(h);
        } else {
            set(h,HEADING,log?L"暂无提交":L"工作区干净");
            detail(h,log?"首次提交后，历史记录会显示在这里。":"没有本地变更。\n\n编辑仓库中的文件后按 F5 查看差异，或切换到「历史记录」浏览提交。");
        }
        controls(h);arrange(h);
        RedrawWindow(h,nullptr,nullptr,RDW_ALLCHILDREN|RDW_INVALIDATE);
    }
    size_t changeCount=0;
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        auto result=task.get();
        if(operation=="diff") {
            if(!localMode)return;
            if(deferred) {
                int id=deferred;deferred=0;previewQueued=false;
                command(h,id,0);return;
            }
            if(previewQueued){previewQueued=false;preview(h);return;}
            patchView.load(h,result.value("text",result.value("error","")));
            controls(h);return;
        }
        if(!result.value("ok",false)) {
            if(result.value("missing",false) && operation=="changes" && !pendingPath.empty()) {
                auto prompt=wide(pendingPath)+L"\n\n此目录没有本地 Git 仓库。要在这里初始化 main 分支吗？\n不会自动暂存、提交或上传文件。";
                if(MessageBoxW(h,prompt.c_str(),L"创建本地仓库",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES) {
                    start(h,{{"op","init"}});return;
                }
            }
            pendingPath.clear();
            set(h,STATUS,wide(result.value("error","操作失败")));
            controls(h);if(!localMode)syncToolbar(h);
            return;
        }
        if(operation=="changes" || operation=="history") {
            if(!pendingPath.empty()) {
                path=std::move(pendingPath);pendingPath.clear();cursor=0;
                std::erase(recent,path);recent.insert(recent.begin(),path);
                if(recent.size()>10)recent.resize(10);
                set(h,LOCAL_SUMMARY,L"");set(h,LOCAL_BODY,L"");
            }
            render(h,result,operation=="history");
        } else {
            if(operation=="commit"){set(h,LOCAL_SUMMARY,L"");set(h,LOCAL_BODY,L"");}
            start(h,{{"op","changes"}});
        }
    }
    void open(HWND h,std::string folder={}) {
        if(folder.empty()) {
            IFileOpenDialog* dialog=nullptr;
            if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))) {
                set(h,STATUS,L"无法打开目录选择器");return;
            }
            dialog->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);
            dialog->SetTitle(L"打开仓库，或选择要初始化的文件夹");
            IShellItem* item=nullptr;
            if(SUCCEEDED(dialog->Show(h)) && SUCCEEDED(dialog->GetResult(&item))) {
                PWSTR raw=nullptr;
                if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&raw))) {
                    auto utf=std::filesystem::path(raw).u8string();
                    folder.assign(utf.begin(),utf.end());CoTaskMemFree(raw);
                }
                item->Release();
            }
            dialog->Release();
        }
        if(folder.empty())return;
        pendingPath=std::move(folder);
        start(h,{{"op","changes"}});
    }
    bool command(HWND h,int id,int notification) {
        if(id==LOCAL_SUMMARY && notification==EN_CHANGE){controls(h);return true;}
        if(id==ITEMS){
            if(notification==LBN_SELCHANGE && !busy())preview(h);
            return true;
        }
        if(task.valid()) {
            if(operation=="diff" && (id==LOCAL_CHANGES || id==LOCAL_HISTORY || id==RELOAD))deferred=id;
            return true;
        }
        if(id==LOCAL_CHANGES || id==LOCAL_HISTORY || id==RELOAD) {
            if(id!=RELOAD)cursor=0;
            start(h,{{"op",id==LOCAL_HISTORY || (id==RELOAD && localLog)?"history":"changes"}});
        } else if(id==LOCAL_STAGE && !localLog && size_t(cursor)<rows.size()) {
            auto row=rows.at(cursor);
            start(h,{{"op",row.value("staged",false)?"unstage":"stage"},{"path",row.at("path")},{"version",version}});
        } else if(id==LOCAL_COMMIT && !localLog && staged) {
            auto message=readField(h,LOCAL_SUMMARY);
            if(!text(h,LOCAL_BODY).empty())message+="\n\n"+readField(h,LOCAL_BODY);
            Json q={{"op","commit"},{"message",message},{"version",version},{"count",staged},{"author",author},{"email",email}};
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(COMMIT_DIALOG),h,confirmCommit,(LPARAM)&q)==IDOK)
                start(h,std::move(q));
        }
        return true;
    }
} desktop;

int popup(HWND h,int id,HMENU menu) {
    RECT r{};GetWindowRect(GetDlgItem(h,id),&r);
    int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,r.left,r.bottom,0,h,nullptr);
    DestroyMenu(menu);return choice;
}
std::wstring menuText(std::wstring name) {
    for(size_t n=0;(n=name.find(L'&',n))!=std::wstring::npos;n+=2)name.insert(n,1,L'&');
    return name;
}
INT_PTR CALLBACK branchProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        SetWindowLongPtrW(h,DWLP_USER,l);
        send(h,NEW_BRANCH,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 feature/navigation");
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK) {
        auto name=readField(h,NEW_BRANCH);
        if(name.empty()){SetFocus(GetDlgItem(h,NEW_BRANCH));return TRUE;}
        *reinterpret_cast<std::string*>(GetWindowLongPtrW(h,DWLP_USER))=name;
        EndDialog(h,IDOK);return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    return FALSE;
}
void toolbarMenu(HWND h,int id) {
    if(desktop.task.valid())return;
    if(id==BRANCH_PICK && !localMode) {
        int at=overviewIndex();
        if(at>=0) {
            remember(h);history.push_back({{"op","branches"},{"repo",history.at(at).at("repo")}});
            refresh(h);
        }
        return;
    }
    HMENU menu=CreatePopupMenu();
    auto add=[&](int command,const std::wstring& label,bool checked=false){
        AppendMenuW(menu,MF_STRING|(checked?MF_CHECKED:0),command,menuText(label).c_str());
    };
    auto separator=[&]{AppendMenuW(menu,MF_SEPARATOR,0,nullptr);};
    if(id==BRANCH_PICK) {
        int n=1;
        for(const auto& branch:desktop.branches)add(n++,wide(branch.get<std::string>()),branch==desktop.version.at("branch"));
        separator();add(n,L"新建分支…");
        auto i=popup(h,id,menu);
        if(i==n) {
            std::string name;
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(BRANCH_DIALOG),h,branchProc,(LPARAM)&name)==IDOK)
                desktop.start(h,{{"op","createBranch"},{"version",desktop.version},{"target",name}});
        } else if(i && desktop.branches.at(i-1)!=desktop.version.at("branch"))
            desktop.start(h,{{"op","checkout"},{"version",desktop.version},{"target",desktop.branches.at(i-1)}});
        return;
    }
    if(id==REPOSITORY) {
        add(LOCAL_OPEN,L"打开本地仓库…");
        if(localMode)add(LOCAL_INFO,L"在资源管理器中查看");
        if(!desktop.recent.empty())separator();
        int n=2000;
        for(auto& path:desktop.recent)add(n++,wide(path),localMode && path==desktop.path);
        separator();add(WORKBENCH,selected<0?L"返回欢迎页":L"返回 GitHub 工作台");
    } else {
        int n=2000;
        for(const auto& profile:accounts){add(n,wide(display(profile)),n-2000==selected);++n;}
        if(!accounts.empty())separator();
        add(QUICK_LOGIN,L"登录 GitHub…");add(NEW_ACCOUNT,L"添加 Token 或 SSH…");
        if(selected>=0)add(EDIT_ACCOUNT,L"当前账号设置…");
        add(ACCOUNT_CENTER,L"账号管理…");add(ROUTE_CENTER,L"代理管理…");separator();
        if(selected>=0 && !accounts.at(selected).contains("sshRepo"))add(AUTHORIZE,L"授权其他应用…");
        if(selected>=0)add(EXPORT_ZIP,L"导出加密 ZIP…");
        add(IMPORT_ZIP,L"从加密备份恢复…");
    }
    auto choice=popup(h,id,menu);
    if(choice>=2000) {
        if(id==REPOSITORY)desktop.open(h,desktop.recent.at(choice-2000));
        else {remember(h);selectAccount(h,choice-2000);}
    } else if(choice==WORKBENCH)selectAccount(h,selected);
    else if(choice==LOCAL_INFO)ShellExecuteW(h,L"open",wide(desktop.path).c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    else if(choice)SendMessageW(h,WM_COMMAND,choice,0);
}
