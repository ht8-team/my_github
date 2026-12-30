// Use the real picker and a disposable Git repository. An unexpected prompt
// should fail promptly even while DialogBox is running its own message loop.
struct SwitchPolicyDriver {
    const wchar_t* target;
    bool picked=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(ok)return;
        std::cerr<<"Switch policy failed at "<<line<<" version "<<desktop.version.dump()
                 <<" staged "<<desktop.staged<<" rows "<<rows.size()<<std::endl;
        std::exit(441);
    }
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<SwitchPolicyDriver*>(GetPropW(h,L"SwitchPolicyDriver"));
        if(!self)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto dlg=pickerTestPopup(h);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        check(!GetDlgItem(dlg,SWITCH_BRING),__LINE__);
        if(self->picked || !GetDlgItem(dlg,PICKER_LIST))return;
        auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
        check(picker && picker->branchPanel(),__LINE__);
        set(dlg,QUERY,self->target);
        auto pos=picker->selectedRow(dlg);
        check(size_t(pos)<picker->entries.size() && picker->entries.at(pos)==self->target,__LINE__);
        self->picked=true;
        send(dlg,QUERY,WM_KEYDOWN,VK_RETURN);
    }
    void run(HWND h,const auto& settle) {
        check(SetPropW(h,L"SwitchPolicyDriver",this) && SetTimer(h,292,35,tick),__LINE__);
        SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
        check(picked && settle(),__LINE__);
        KillTimer(h,292);RemovePropW(h,L"SwitchPolicyDriver");
    }
};
void switchPolicyWindows(HWND h,bool night,const auto& settle) {
    auto check=SwitchPolicyDriver::check;
    desktop.open(h,night?"switch-policy-dark":"switch-policy-light");
    check(settle() && desktop.version.at("branch")=="main" && desktop.staged==1 && rows.size()==3,__LINE__);
    auto initial=preferences;
    auto dirty=[&](const char* branch) {
        return desktop.version.at("branch")==branch && desktop.staged==1 && rows.size()==3 && localView.stashes.empty();
    };
    OptionDriver{OPT_SWITCH_BRING}.run(h,7);
    SwitchPolicyDriver{L"topic"}.run(h,settle);
    check(dirty("topic"),__LINE__);
    auto before=desktop.version;
    SwitchPolicyDriver{L"collision"}.run(h,settle);
    check(dirty("topic") && desktop.version==before,__LINE__);
    OptionDriver{OPT_SWITCH_LEAVE}.run(h,7);
    SwitchPolicyDriver{L"main"}.run(h,settle);
    check(desktop.version.at("branch")=="main" && rows.empty() && localView.stashes.empty(),__LINE__);
    SwitchPolicyDriver{L"topic"}.run(h,settle);
    check(desktop.version.at("branch")=="topic" && rows.empty() && localView.stashes.size()==1,__LINE__);
    send(h,STASH_VIEW,BM_CLICK);
    check(settle() && localView.stash && localView.files.size()==3 && snapshot(h,L"switch-policy-stash"),__LINE__);
    send(h,STASH_RESTORE,BM_CLICK);
    check(settle() && dirty("topic"),__LINE__);
    OptionDriver{OPT_SWITCH_BRING}.run(h,7);
    SwitchPolicyDriver{L"main"}.run(h,settle);
    check(dirty("main"),__LINE__);
    OptionDriver{OPT_SWITCH_ASK}.run(h,7);
    check(preferences==initial,__LINE__);
    std::cout<<"PASS branch switch preferences, collision, stash, restore and carry"<<std::endl;
}
