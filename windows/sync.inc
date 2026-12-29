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
INT_PTR CALLBACK syncProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto job=reinterpret_cast<GitJob*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        job=reinterpret_cast<GitJob*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        auto target=job->query.contains("parent")?job->query.at("parent").value("repo",""):job->query.value("repo","");
        set(h,HEADING,job->title+L"    "+wide(target));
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
        } else if(!job->progress.cancel && job->query.value("op","")=="fetchLfs" && job->progress.objects) {
            set(h,INFO,L"已校验 "+displayCount(job->progress.received.load())+L" / "+displayCount(job->progress.objects.load())+
                L" 个原件    ·    已下载 "+displayDecimal(job->progress.bytes.load()/1048576.)+L" MiB");
        } else if(!job->progress.cancel && job->progress.bytes)
            set(h,INFO,L"已传输 "+std::to_wstring((job->progress.bytes.load()+1023)/1024)+L" KiB");
        return TRUE;
    }
    return FALSE;
}
