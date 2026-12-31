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
#ifdef MYGH_SCREEN_FIXTURE
// Only the network boundary is substituted in the UI fixture.
Json fixturePushRequest,fixturePushResponse;
#endif
struct GitJob {
    Json account=Json::object(),query=Json::object(),result;
    std::string path;
    std::wstring title;
    mygh::Transfer progress;
    std::future<Json> task;
    Json uploadPlan;
    std::promise<bool> approval;
    std::atomic_bool reviewPending{false};
    bool confirmUpload(const Json& plan) {
        if(progress.cancel)return false;
        auto decision=approval.get_future();
        uploadPlan=plan;
        reviewPending=true;
        return decision.get();
    }
    Json transfer() {
#ifdef MYGH_SCREEN_FIXTURE
        if(query.value("op","")=="pushTag") {
            fixturePushRequest=query;
            return fixturePushResponse;
        }
#endif
        if(query.contains("commitCheckout")) {
            try {
                auto& checkout=query.at("commitCheckout");
                auto library=repositories::Library::read(recentFolder(),query.value("confirmedId",""));
                if(!library.pushAfterCommit(path,query.value("repo",""),checkout))
                    return {{"ok",false},{"error","工作树的推送选项已变化，请重新打开仓库"}};
                // Bind the fresh index to the exact commit just created, never
                // to a later commit made while the progress window was opening.
                auto state=mygh::local(path,{{"op","syncStatus"},{"restoreCheckout",checkout}});
                if(!state.value("ok",false) || state.at("version").value("head","")!=query.value("committedHead","") ||
                   state.at("version").value("branch","")!=query.value("localBranch","") ||
                   state.at("origin").value("repo","")!=query.value("repo","") ||
                   state.at("origin").value("syncBlocked",false) ||
                   state.at("origin").value("branch",query.value("localBranch",""))!=query.value("originBranch","") ||
                   state.at("trackingTips").value("origin/"+query.value("originBranch",""),"")!=query.value("reviewedTip",""))
                    return {{"ok",false},{"error","本地提交、分支或推送目标已变化，请先刷新并核对"}};
                auto approved=query;
                approved["version"]=state.at("version");
#ifdef MYGH_SCREEN_FIXTURE
                fixturePushRequest=approved;
                return fixturePushResponse;
#else
                return mygh::remote(path,account,approved,progress);
#endif
            } catch(const std::exception&) {
                return {{"ok",false},{"error","无法核对本机工作树和推送设置，请重新打开仓库"}};
            }
        }
        return mygh::remote(path,account,query,progress);
    }
    std::wstring route() const {
        auto mode=account.value("mode","direct");
        return (account.empty()?std::wstring(L"匿名访问公开仓库"):wide(display(account)))+
            L"    ·    "+(mode=="http"?L"HTTP 代理":mode=="socks5"?L"SOCKS5 代理":L"直连");
    }
};
INT_PTR CALLBACK syncTargetProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        auto& job=*reinterpret_cast<GitJob*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        const auto& version=job.query.at("version");
        bool push=job.query.at("op")=="push";
        auto local=wide(version.value("branch",""));
        auto remote=L"origin/"+wide(job.query.value("originBranch",""));
        SetWindowTextW(h,push?L"确认推送":L"确认快进拉取");
        set(h,HEADING,wide(job.query.value("repo","")));
        set(h,ROUTE_TITLE,job.route());
        set(h,SYNC_FROM_LABEL,push?L"本地来源":L"远程来源");
        set(h,SYNC_TO_LABEL,push?L"远程目标":L"本地目标");
        set(h,SYNC_FROM,push?local:remote);
        set(h,SYNC_TO,push?remote:local);
        set(h,SYNC_HEAD,wide(version.value("head","")));
        set(h,INFO,push?L"只推送已提交的更改，不会强制推送。上传 Git LFS 原件前会另行确认。":
            L"先抓取远程提交。仅当工作区干净且可以快进时更新本地分支。");
        if(job.query.contains("reviewedTip")) {
            auto tip=wide(job.query.value("reviewedTip",""));
            set(h,INFO,L"预览的远程提交  "+tip+L"\r\n"+
                (push?L"远程提交变化时停止推送。上传 Git LFS 原件前会另行确认。":
                      L"远程提交变化时仅抓取，工作区干净时才会快进。"));
        }
        set(h,IDOK,push?L"推送":L"快进拉取");
        if(job.query.at("op")=="fetchParentBase") {
            const auto& parent=job.query.at("parent");
            SetWindowTextW(h,L"核对上游默认分支");
            set(h,HEADING,wide(parent.value("repo","")));
            set(h,SYNC_FROM_LABEL,L"上游来源");
            set(h,SYNC_FROM,wide(parent.value("repo","")+":"+parent.value("branch","")));
            set(h,INFO,L"仅抓取上游默认分支到独立缓存。预览后再确认是否合并，不会推送。");
            set(h,IDOK,L"抓取并预览");
        }
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,SYNC_HEAD,WM_SETFONT,(WPARAM)mono,TRUE);
        styleDialog(h);
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && (LOWORD(w)==IDCANCEL || LOWORD(w)==IDOK))) {
        EndDialog(h,msg==WM_CLOSE?IDCANCEL:LOWORD(w));return TRUE;
    }
    return FALSE;
}
INT_PTR CALLBACK lfsUploadProc(HWND,UINT,WPARAM,LPARAM);
bool pollUpload(HWND h,GitJob& job) {
    if(!job.reviewPending.exchange(false))return false;
    // The worker owns the live push negotiation. Keep all Win32 controls on
    // the UI thread and return just the user's decision.
    auto approved=!job.progress.cancel &&
        DialogBoxParamW(app,MAKEINTRESOURCEW(LFS_UPLOAD_DIALOG),h,lfsUploadProc,(LPARAM)&job)==IDOK;
    job.approval.set_value(approved);
    return true;
}
INT_PTR CALLBACK syncProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto job=reinterpret_cast<GitJob*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        job=reinterpret_cast<GitJob*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        auto target=job->query.contains("parent")?job->query.at("parent").value("repo",""):job->query.value("repo","");
        set(h,HEADING,job->title+L"    "+wide(target));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,ROUTE_TITLE,job->route());set(h,INFO,L"正在连接 github.com…");
        send(h,SYNC_PROGRESS,PBM_SETMARQUEE,TRUE,35);
        job->progress.confirmLfs=[job](const Json& plan){return job->confirmUpload(plan);};
        try {job->task=std::async(std::launch::async,[job]{return job->transfer();});}
        catch(const std::exception&) {
            job->result={{"ok",false},{"error","无法启动传输，请稍后重试"}};
            EndDialog(h,IDOK);return TRUE;
        }
        SetTimer(h,1,100,nullptr);return TRUE;
    }
    if(!job)return FALSE;
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        job->progress.cancel=true;enabled(h,IDCANCEL,false);
        set(h,INFO,L"正在停止传输，请稍候…");return TRUE;
    }
    if(msg==WM_TIMER && job->task.valid()) {
        if(pollUpload(h,*job))return TRUE;
        if(job->task.wait_for(0s)==std::future_status::ready) {
            KillTimer(h,1);
            try {job->result=job->task.get();}
            catch(const std::exception&){job->result={{"ok",false},{"error","未能确认传输结果，请刷新后核对"}};}
            EndDialog(h,IDOK);
        } else if(!job->progress.cancel && job->progress.lfsScanning) {
            set(h,INFO,L"正在核对待推送的提交和远端 Git LFS 原件…");
        } else if(!job->progress.cancel && job->progress.lfsTotal) {
            auto done=job->progress.lfsSent.load(),total=job->progress.lfsTotal.load();
            set(h,INFO,done==total?L"原件已上传，正在推送 Git 提交…":
                L"Git LFS    "+displayCount(done)+L" / "+displayCount(total)+L" 个原件完成    ·    已上传 "+
                displayDecimal(job->progress.lfsBytes.load()/1048576.)+L" MiB");
        } else if(!job->progress.cancel && job->query.value("op","")=="fetchLfs" && job->progress.objects) {
            set(h,INFO,L"已校验 "+displayCount(job->progress.received.load())+L" / "+displayCount(job->progress.objects.load())+
                L" 个原件    ·    已下载 "+displayDecimal(job->progress.bytes.load()/1048576.)+L" MiB");
        } else if(!job->progress.cancel && job->progress.bytes)
            set(h,INFO,L"已传输 "+std::to_wstring((job->progress.bytes.load()+1023)/1024)+L" KiB");
        return TRUE;
    }
    return FALSE;
}
