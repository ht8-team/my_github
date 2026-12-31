// A temporary repository has the other fixture user's privacy address.
// Exercise both temporary and persistent corrections through native controls.
struct AddressDriver {
    enum Mode {Identity,Cancel,Commit};
    Mode mode;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Commit address failed at "<<line<<std::endl;std::exit(497);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<AddressDriver*>(GetPropW(owner,L"AddressDriver"));
        if(!self || self->seen)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h))return;
        self->seen=true;
        auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
        const std::wstring old=L"102+cloud-demo@users.noreply.github.com";
        check(text(h,AUTHOR_EMAIL)==old && visible(COMMIT_EMAIL_WARNING) &&
            text(h,COMMIT_EMAIL_WARNING).find(L"ID")!=std::wstring::npos,__LINE__);
        if(self->mode==Identity) {
            check(!visible(HEADING) && text(h,COMMIT_PROFILE).find(L"lin-demo")!=std::wstring::npos &&
                snapshot(h,L"identity-mismatch"),__LINE__);
            send(h,IDCANCEL,BM_CLICK);return;
        }
        check(visible(COMMIT_NOREPLY) && !visible(COMMIT_EMAIL_HINT) && IsWindowEnabled(GetDlgItem(h,IDOK)) &&
            IsDlgButtonChecked(h,COMMIT_SIGN_OFF)==BST_CHECKED && snapshot(h,L"commit-address-warning"),__LINE__);
        if(self->mode==Cancel) {
            set(h,AUTHOR_EMAIL,L"cloud-demo@users.noreply.github.com");
            check(visible(COMMIT_EMAIL_WARNING) && text(h,COMMIT_EMAIL_WARNING).find(L"用户名")!=std::wstring::npos,__LINE__);
            set(h,AUTHOR_EMAIL,L"101+previous-name@users.noreply.github.com");
            check(!visible(COMMIT_EMAIL_WARNING) && visible(COMMIT_EMAIL_HINT),__LINE__);
            set(h,AUTHOR_EMAIL,L"lin@example.invalid");
            check(!visible(COMMIT_EMAIL_WARNING) && IsWindowEnabled(GetDlgItem(h,COMMIT_NOREPLY)),__LINE__);
            set(h,AUTHOR_EMAIL,old);
        }
        send(h,COMMIT_NOREPLY,BM_CLICK);
        check(text(h,AUTHOR_NAME)==L"Lin Chen" && text(h,AUTHOR_EMAIL)==L"101+lin-demo@users.noreply.github.com" &&
            !visible(COMMIT_EMAIL_WARNING) && visible(COMMIT_EMAIL_HINT) && !IsWindowEnabled(GetDlgItem(h,COMMIT_NOREPLY)) &&
            text(h,BODY_INPUT).find(L"Signed-off-by: Lin Chen <101+lin-demo@users.noreply.github.com>")!=std::wstring::npos &&
            text(h,BODY_INPUT).find(old)==std::wstring::npos,__LINE__);
        if(self->mode==Cancel) {
            send(h,AUTHOR_EMAIL,WM_UNDO);
            check(text(h,AUTHOR_EMAIL)==old && visible(COMMIT_EMAIL_WARNING),__LINE__);
        } else check(snapshot(h,L"commit-address-once"),__LINE__);
        send(h,self->mode==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
    void run(HWND h) {
        check(SetPropW(h,L"AddressDriver",this) && SetTimer(h,298,40,tick),__LINE__);
        send(h,mode==Identity?COMMIT_IDENTITY:LOCAL_COMMIT,BM_CLICK);
        KillTimer(h,298);RemovePropW(h,L"AddressDriver");
        check(seen,__LINE__);
    }
};
void commitAddressWindows(HWND h,bool night,const auto& settle) {
    auto check=AddressDriver::check;
    desktop.open(h,night?"noreply-dark":"noreply-light");
    check(settle() && selected==0 && !gitSettings().custom() && rows.size()==1 && localView.emailWarning &&
        text(h,COMMIT_IDENTITY).find(L"ID")!=std::wstring::npos,__LINE__);
    auto original=preferences;
    auto draftSettings=preferences;
    CommitProfiles profiles(draftSettings,selected);
    auto editor=CreateDialogParamW(app,MAKEINTRESOURCEW(COMMIT_PROFILES_DIALOG),h,CommitProfiles::proc,LPARAM(&profiles));
    check(editor && text(editor,PROFILE_SOURCE).find(L"Git")!=std::wstring::npos &&
        text(editor,PROFILE_PREVIEW).find(wide(desktop.gitEmail))!=std::wstring::npos &&
        text(editor,COMMIT_EMAIL_WARNING).find(L"不匹配")!=std::wstring::npos &&
        snapshot(editor,L"commit-profiles-repository"),__LINE__);
    DestroyWindow(editor);
    check(draftSettings==original && desktop.gitEmail=="102+cloud-demo@users.noreply.github.com",__LINE__);
    auto before=desktop.version;
    set(h,LOCAL_SUMMARY,L"核对提交账号");
    desktop.toggleCommitOption(h,COMMIT_SIGN_OFF);
    auto draft=desktop.draft(h);
    check(snapshot(h,L"changes-identity-warning"),__LINE__);
    AddressDriver{AddressDriver::Identity}.run(h);
    AddressDriver{AddressDriver::Cancel}.run(h);
    check(desktop.draft(h)==draft && desktop.version==before && preferences==original && !desktop.task.valid(),__LINE__);
    OptionDriver{COMMIT_NOREPLY}.run(h,1);
    check(!localView.emailWarning && desktop.author=="lin-demo" && desktop.email=="101+lin-demo@users.noreply.github.com" &&
        desktop.gitEmail=="102+cloud-demo@users.noreply.github.com" && desktop.draft(h)==draft &&
        preferences.forAccount("102")==original.forAccount("102") && localView.signOff,__LINE__);
    OptionDriver{OPT_CUSTOM}.run(h,1);
    check(localView.emailWarning && preferences==original && desktop.email==desktop.gitEmail && desktop.author=="Lin Chen",__LINE__);
    AddressDriver{AddressDriver::Commit}.run(h);
    check(settle() && desktop.version.at("head")!=before.at("head") && rows.empty() && desktop.draft(h).empty() &&
        desktop.email==desktop.gitEmail && preferences==original && localView.emailWarning,__LINE__);
    std::cout<<"PASS commit address: avatar, sign-off, undo, account isolation, profile save and one-time commit"<<std::endl;
}
