std::wstring chooseDirectory(HWND h,const wchar_t* caption) {
    std::wstring folder;
    IFileOpenDialog* dialog=nullptr;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))) {
        set(h,STATUS,L"无法打开目录选择器");return {};
    }
    dialog->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);
    dialog->SetTitle(caption);
    IShellItem* item=nullptr;
    if(SUCCEEDED(dialog->Show(h)) && SUCCEEDED(dialog->GetResult(&item))) {
        PWSTR raw=nullptr;
        if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&raw))) {
            folder=raw;CoTaskMemFree(raw);
        }
        item->Release();
    }
    dialog->Release();
    return folder;
}
std::string utfPath(const std::filesystem::path& p) {
    auto utf=p.u8string();
    return {utf.begin(),utf.end()};
}
struct GitJob {
    Json account=Json::object(),query=Json::object(),result;
    std::string path;
    std::wstring title;
    mygh::Transfer progress;
    std::future<Json> task;
    std::wstring route() const {
        auto mode=account.value("mode","direct");
        return (account.empty()?std::wstring(L"匿名访问公开仓库"):wide(display(account)))+
            L"    ·    "+(mode=="http"?L"HTTP 代理":mode=="socks5"?L"SOCKS5 代理":L"直连");
    }
};
void clonePreview(HWND h,GitJob& job) {
    enabled(h,IDOK,false);
    try {
        auto name=mygh::githubRepository(readField(h,CLONE_SOURCE));
        auto folder=std::filesystem::path(text(h,CLONE_TARGET));
        if(!folder.is_absolute()){set(h,INFO,L"请选择本地父目录");return;}
        auto leaf=name.substr(name.find('/')+1);
        auto dest=folder/wide(leaf);
        if(leaf.ends_with('.') || !std::filesystem::is_directory(folder) || std::filesystem::exists(dest)) {
            set(h,INFO,L"请检查父目录，并确保同名文件夹尚不存在。");return;
        }
        job.query["repo"]=name;job.path=utfPath(dest);
        set(h,INFO,L"克隆到    "+dest.wstring());enabled(h,IDOK,true);
    } catch(const std::filesystem::filesystem_error&){set(h,INFO,L"无法访问目标目录");}
      catch(const std::exception&){set(h,INFO,L"请输入 owner/repo 或 GitHub HTTPS 地址。");}
}
INT_PTR CALLBACK cloneProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto job=reinterpret_cast<GitJob*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        job=reinterpret_cast<GitJob*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,ROUTE_TITLE,job->route());
        send(h,CLONE_SOURCE,EM_SETCUEBANNER,TRUE,(LPARAM)L"https://github.com/owner/repo.git");
        set(h,CLONE_SOURCE,wide(job->query.value("repo","")));
        PWSTR docs=nullptr;
        if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents,0,nullptr,&docs))) {
            set(h,CLONE_TARGET,docs);CoTaskMemFree(docs);
        }
        clonePreview(h,*job);return TRUE;
    }
    if(!job || msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(id==CLONE_PICK){
        auto folder=chooseDirectory(h,L"选择父目录，克隆时会创建同名子目录");
        if(!folder.empty())set(h,CLONE_TARGET,folder);
        return TRUE;
    }
    if(id==IDOK || ((id==CLONE_SOURCE || id==CLONE_TARGET) && HIWORD(w)==EN_CHANGE)) {
        clonePreview(h,*job);
        if(id==IDOK && IsWindowEnabled(GetDlgItem(h,IDOK)))EndDialog(h,IDOK);
        return TRUE;
    }
    return FALSE;
}
INT_PTR CALLBACK syncProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto job=reinterpret_cast<GitJob*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        job=reinterpret_cast<GitJob*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        set(h,HEADING,job->title+L"    "+wide(job->query.value("repo","")));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,ROUTE_TITLE,job->route());set(h,INFO,L"正在连接 github.com…");
        send(h,SYNC_PROGRESS,PBM_SETMARQUEE,TRUE,35);
        job->task=std::async(std::launch::async,[job]{
            return mygh::remote(job->path,job->account,job->query,job->progress);
        });
        SetTimer(h,1,100,nullptr);return TRUE;
    }
    if(!job)return FALSE;
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        job->progress.cancel=true;enabled(h,IDCANCEL,false);
        set(h,INFO,L"正在停止传输，请稍候…");return TRUE;
    }
    if(msg==WM_TIMER && job->task.valid()) {
        if(job->task.wait_for(0s)==std::future_status::ready) {
            KillTimer(h,1);job->result=job->task.get();EndDialog(h,IDOK);
        } else if(!job->progress.cancel && job->progress.bytes)
            set(h,INFO,L"已传输 "+std::to_wstring((job->progress.bytes.load()+1023)/1024)+L" KiB");
        return TRUE;
    }
    return FALSE;
}
