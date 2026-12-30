struct DavDialog {
    BackupKey key;
    std::string pending;
    void wipe(){SecureZeroMemory(pending.data(),pending.size());pending.clear();}
    ~DavDialog(){wipe();}
    std::future<Json> task;
    Json preview,chosen;
    bool uploading=false;
};
INT_PTR CALLBACK davProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto state=reinterpret_cast<DavDialog*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        state=reinterpret_cast<DavDialog*>(l);
        if(!state)return FALSE;
        SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        send(h,SERVER,EM_SETCUEBANNER,TRUE,(LPARAM)L"https://dav.example.com/backups/mygithub.zip");
        send(h,PASS_INPUT,EM_SETLIMITTEXT,0);state->key.init(h,ZIP_AGAIN);
        enabled(h,ACCOUNTS,false);enabled(h,DAV_UPLOAD,!accounts.empty());
        return TRUE;
    }
    if(!state)return FALSE;
    auto controls=[&](bool ready){
        for(int id:{SERVER,USER_INPUT,PASS_INPUT,ZIP_AGAIN,IDOK,IDCANCEL,DAV_UPLOAD})enabled(h,id,ready);
        enabled(h,DAV_UPLOAD,ready && !accounts.empty());
    };
    if(msg==WM_TIMER && state->task.valid() && state->task.wait_for(0s)==std::future_status::ready) {
        KillTimer(h,1);
        controls(true);
        try {
            auto result=state->task.get();
            state->key.remember(h,state->pending);state->wipe();
            if(state->uploading) {
                MessageBoxW(h,L"已更新远端加密备份。",L"WebDAV",MB_OK);
                EndDialog(h,IDCANCEL);
                return TRUE;
            }
            send(h,ACCOUNTS,CB_RESETCONTENT);
            if(!result.is_array() || result.empty()){set(h,INFO,L"备份中没有可恢复的账号。");return TRUE;}
            for(size_t i=0;i<result.size();++i) {
                const auto& item=result.at(i);
                auto name=wide(display(item)+" · "+item.value("mode","direct"));
                if(send(h,ACCOUNTS,CB_ADDSTRING,0,LPARAM(name.c_str()))!=LRESULT(i)) {
                    send(h,ACCOUNTS,CB_RESETCONTENT);
                    set(h,INFO,L"无法列出全部档案，请重新下载。");return TRUE;
                }
            }
            state->preview=std::move(result);
            for(int id:{SERVER,USER_INPUT,PASS_INPUT,ZIP_AGAIN,DAV_UPLOAD})enabled(h,id,false);
            enabled(h,ACCOUNTS,true);send(h,ACCOUNTS,CB_SETCURSEL,0);
            set(h,INFO,L"请选择要恢复的账号。核对后点「保存」才会更新本机档案。");
            set(h,IDOK,L"核对账号");
        } catch(const Json::exception&){set(h,INFO,L"备份档案无效");}
          catch(const std::runtime_error& ex){
              auto message=wide(ex.what());
              if(message.find(L"备份密码")!=message.npos)state->key.failed(h,ZIP_AGAIN);
              set(h,INFO,message);
          }
          catch(...){set(h,INFO,L"无法同步备份");}
        state->wipe();
        return TRUE;
    }
    if(msg==WM_CLOSE && state->task.valid())return TRUE;
    if(msg!=WM_COMMAND)return FALSE;
    if(state->task.valid())return TRUE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK && LOWORD(w)!=DAV_UPLOAD)return FALSE;
    if(state->preview.is_array()) {
        auto index=send(h,ACCOUNTS,CB_GETCURSEL);
        if(index>=0 && size_t(index)<state->preview.size()) {
            state->chosen=state->preview.at(size_t(index));
            EndDialog(h,IDOK);
        }
        return TRUE;
    }
    state->uploading=LOWORD(w)==DAV_UPLOAD;
    if(state->uploading && MessageBoxW(h,L"将全部账号令牌、SSH 私钥、口令和代理配置加密后上传。远端同一账号会更新。继续？",
        L"确认上传到 WebDAV",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return TRUE;
    Json server={{"url",readField(h,SERVER)},{"user",readField(h,USER_INPUT)},{"password",readField(h,PASS_INPUT)}};
    if(!state->key.take(h,ZIP_AGAIN,state->pending))return TRUE;
    set(h,PASS_INPUT,L"");set(h,ZIP_AGAIN,L"");
    controls(false);set(h,INFO,L"正在同步加密备份…");
    try {
        state->task=std::async(std::launch::async,[server=std::move(server),password=state->pending,
            records=state->uploading?Json(accounts):Json(nullptr)]{
            return mygh::syncProfiles(server,password,records);
        });
        SetTimer(h,1,100,nullptr);
    } catch(...) {controls(true);set(h,INFO,L"无法启动同步");}
    return TRUE;
}
