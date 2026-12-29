// Changes are staged in OptionsForm. Only a previously saved key may be
// copied, so cancelling either dialog cannot orphan a key in GitHub settings.
struct SigningForm {
    prefs::GitSettings profile;
    std::string owner;
    void render(HWND h) {
        bool ready=!profile.key.empty();
        bool saved=ready && profile.key==preferences.forAccount(owner).key;
        set(h,HEADING,L"SSH 提交签名    ·    "+(selected<0?std::wstring(L"本地档案"):wide(display(accounts.at(selected)))));
        set(h,SIGN_DESCRIPTION,L"为此档案创建或修改的提交签名。\r\n密钥仅限本机 Windows 用户使用，不随账号备份或同步。");
        set(h,SIGN_FINGERPRINT,ready?wide(mygh::sshsig::fingerprint(profile.key.publicKey)):L"尚未创建签名密钥");
        set(h,BODY_INPUT,saved?wide(profile.key.publicKey):ready?L"保存选项后可在这里查看并复制公钥。":L"创建后会显示本机密钥的 SHA-256 指纹。");
        enabled(h,SIGN_ENABLED,ready);
        CheckDlgButton(h,SIGN_ENABLED,profile.sign?BST_CHECKED:BST_UNCHECKED);
        enabled(h,SIGN_COPY,saved);
        enabled(h,SIGN_CREATE,!ready);
        set(h,SIGN_CREATE,ready?L"已创建密钥":L"创建专用密钥");
        set(h,INFO,saved?L"在 GitHub 的 SSH and GPG keys 中添加 Signing Key。\r\n提交时请使用该账号已验证的邮箱。":
            ready?L"点击「完成」并保存选项，然后重新打开此页复制公钥。":L"密钥使用 Ed25519，不会更改 Git 配置或复用 SSH 登录密钥。");
    }
    static INT_PTR CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<SigningForm*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            for(int id:{SIGN_DESCRIPTION,INFO,SIGN_FINGERPRINT})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
            reinterpret_cast<SigningForm*>(l)->render(h);
            return TRUE;
        }
        if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg!=WM_COMMAND || !self)return FALSE;
        switch(LOWORD(w)) {
            case SIGN_CREATE:
                if(self->profile.key.empty())try {
                    self->profile.key=signing::create(self->owner);
                    self->profile.sign=true;
                    self->render(h);SetFocus(GetDlgItem(h,IDOK));
                } catch(const std::exception& e){set(h,INFO,wide(e.what()));}
                return TRUE;
            case SIGN_COPY:
                if(IsWindowEnabled(GetDlgItem(h,SIGN_COPY)))
                    set(h,SIGN_COPY,Reader::copyUnicode(h,wide(self->profile.key.publicKey))?L"已复制":L"重试复制");
                return TRUE;
            case IDOK:
                self->profile.sign=IsDlgButtonChecked(h,SIGN_ENABLED)==BST_CHECKED;
                EndDialog(h,IDOK);return TRUE;
            case IDCANCEL:EndDialog(h,IDCANCEL);return TRUE;
        }
        return FALSE;
    }
};
