// One DPAPI record per application data directory. Never put a remembered
// password in an edit control, a profile, or the archive that it unlocks.
struct BackupKey {
    std::string saved;
    bool retry=false;
    ~BackupKey(){clear();}
    void clear() {
        SecureZeroMemory(saved.data(),saved.size());saved.clear();
    }
    static std::filesystem::path folder() {
#ifdef MYGH_SCREEN_FIXTURE
        return fixtureSettings/L"backup-key";
#else
        return vault::root().parent_path()/L"backup-key";
#endif
    }
    void init(HWND h,int field) {
        send(h,field,EM_SETLIMITTEXT,0);
        try {
            std::vector<std::filesystem::path> failed;
            auto records=vault::load(folder(),failed);
            if(records.size()==1 && records[0].value("id","")=="0")saved=records[0].value("password","");
        }catch(...) {}
        cue(h,field);
    }
    void cue(HWND h,int field) const {
        auto hint=retry?L"请重新输入备份密码":saved.empty()?L"首次输入后在本机加密保存":L"已记住，留空复用或输入其他密码";
        send(h,field,EM_SETCUEBANNER,TRUE,(LPARAM)hint);
        if(GetDlgItem(h,FORGET_BACKUP))enabled(h,FORGET_BACKUP,!saved.empty());
    }
    bool take(HWND h,int field,std::string& pw) const {
        pw=readField(h,field);
        if(pw.empty() && !retry)pw=saved;
        if(pw.find_first_not_of(" \t")==pw.npos) {
            set(h,INFO,L"请输入备份密码");SetFocus(GetDlgItem(h,field));return false;
        }
        return true;
    }
    void failed(HWND h,int field) {
        retry=true;cue(h,field);SetFocus(GetDlgItem(h,field));
    }
    void remember(HWND h,const std::string& pw) {
        if(pw.empty() || pw==saved)return;
        try {
            vault::save({{"id","0"},{"password",pw}},folder());
            clear();saved=pw;retry=false;
        }catch(...) {
            MessageBoxW(h,L"本次操作成功，但无法记住备份密码。请自行妥善保管。",L"MyGitHub",MB_ICONWARNING);
        }
    }
    void forget(HWND h,int field) {
        try {
            std::filesystem::remove(folder()/L"0.dpapi");
            clear();retry=false;cue(h,field);set(h,INFO,L"已忘记本机密码。旧备份仍需使用原密码。");
        }catch(...) {set(h,INFO,L"无法删除已记住的密码");}
    }
};
