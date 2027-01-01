// Use the real picker and a disposable Git repository. An unexpected prompt
// should fail promptly even while DialogBox is running its own message loop.
struct SwitchPolicyDriver {
    const wchar_t* target;
    enum Blocked { NoBlock,Cancel,Modified,Stash } expected=NoBlock;
    bool picked=false,reviewed=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(ok)return;
        std::cerr<<"Switch policy failed at "<<line<<" version "<<desktop.version.dump()
                 <<" staged "<<desktop.staged<<" rows "<<rows.size()<<std::endl;
        std::exit(441);
    }
    static void writeLocal(const char* content) {
        std::ofstream file(std::filesystem::path(wide(desktop.path))/"local.txt",std::ios::binary);
        file<<content;file.close();check(bool(file),__LINE__);
    }
    void review(HWND dlg) {
        check(picked && expected!=NoBlock && !reviewed && GetFocus()==GetDlgItem(dlg,IDCANCEL) &&
              text(dlg,HEADING).find(target)!=std::wstring::npos && text(dlg,IDOK)==L"搁置更改并继续" &&
              IsWindowEnabled(GetDlgItem(dlg,IDOK)) && send(dlg,SWITCH_BLOCKED_FILES,LB_GETCOUNT)==2,__LINE__);
        reviewed=true;
        auto row=[&](int index) {
            auto n=send(dlg,SWITCH_BLOCKED_FILES,LB_GETTEXTLEN,index);
            check(n>0 && n<256,__LINE__);
            std::wstring value(size_t(n)+1,0);
            check(send(dlg,SWITCH_BLOCKED_FILES,LB_GETTEXT,index,(LPARAM)value.data())==n,__LINE__);
            value.resize(size_t(n));return value;
        };
        auto first=row(0),second=row(1);
        check((first==L"layout.txt" && second==L"local.txt") || (first==L"local.txt" && second==L"layout.txt"),__LINE__);
        if(expected==Cancel) {
            check(snapshot(dlg,L"switch-blocked"),__LINE__);
            SetFocus(GetDlgItem(dlg,SWITCH_BLOCKED_FILES));
            check(send(dlg,SWITCH_BLOCKED_FILES,LB_SETCURSEL,1)==1,__LINE__);
            BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=0x80;
            check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
            auto sequence=GetClipboardSequenceNumber();
            send(dlg,SWITCH_BLOCKED_FILES,WM_KEYDOWN,'C');
            check(SetKeyboardState(saved) && GetClipboardSequenceNumber()!=sequence && copiedText(dlg,second),__LINE__);
        }
        if(expected==Modified)writeLocal("edited during review\n");
        send(dlg,expected==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<SwitchPolicyDriver*>(GetPropW(h,L"SwitchPolicyDriver"));
        if(!self)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto dlg=pickerTestPopup(h);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        if(GetDlgItem(dlg,SWITCH_BLOCKED_FILES)){self->review(dlg);return;}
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
        check(picked && settle() && reviewed==(expected!=NoBlock),__LINE__);
        KillTimer(h,292);RemovePropW(h,L"SwitchPolicyDriver");
    }
};
void switchPolicyWindows(HWND h,bool night,const auto& settle) {
    using Driver=SwitchPolicyDriver;
    auto check=Driver::check;
    auto root=std::filesystem::absolute(night?"switch-policy-dark":"switch-policy-light");
    auto read=[&](const char* name) {
        std::ifstream file(root/name);
        std::string line;std::getline(file,line);return line;
    };
    desktop.open(h,utfPath(root));
    check(settle() && desktop.version.at("branch")=="main" && desktop.staged==1 && rows.size()==3,__LINE__);
    auto initial=preferences;
    auto dirty=[&](const char* branch) {
        return desktop.version.at("branch")==branch && desktop.staged==1 && rows.size()==3 && localView.stashes.empty();
    };
    auto restoreTopic=[&](bool capture) {
        Driver{L"topic"}.run(h,settle);
        check(desktop.version.at("branch")=="topic" && rows.empty() && localView.stashes.size()==1,__LINE__);
        send(h,STASH_VIEW,BM_CLICK);
        check(settle() && localView.stash && localView.files.size()==3 && (!capture || snapshot(h,L"switch-policy-stash")),__LINE__);
        send(h,STASH_RESTORE,BM_CLICK);
        check(settle() && dirty("topic") && read("layout.txt")=="working" && read("local.txt")=="note" &&
              read("ignored.txt")=="private",__LINE__);
        auto staged=mygh::local(desktop.path,{{"op","diff"},{"path","layout.txt"},{"staged",true}});
        check(staged.value("text","").find("+staged")!=std::string::npos,__LINE__);
    };
    OptionDriver{OPT_SWITCH_BRING}.run(h,7);
    Driver{L"topic"}.run(h,settle);
    check(dirty("topic"),__LINE__);
    auto before=desktop.version;
    Driver{L"collision",Driver::Cancel}.run(h,settle);
    check(dirty("topic") && desktop.version==before && read("layout.txt")=="working" && read("local.txt")=="note",__LINE__);
    // An untracked edit changes neither HEAD nor the index. The confirmation
    // must still become stale instead of stashing an unreviewed file.
    Driver{L"collision",Driver::Modified}.run(h,settle);
    desktop.start(h,{{"op","changes"}});
    check(settle() && dirty("topic") && desktop.version==before && read("layout.txt")=="working" &&
          read("local.txt")=="edited during review" && read("ignored.txt")=="private",__LINE__);
    Driver::writeLocal("note\n");
    desktop.start(h,{{"op","changes"}});
    check(settle() && dirty("topic"),__LINE__);
    Driver{L"collision",Driver::Stash}.run(h,settle);
    check(desktop.version.at("branch")=="collision" && rows.empty() && localView.stashes.empty() &&
          read("layout.txt")=="incompatible" && read("local.txt")=="incoming" && read("ignored.txt")=="private" &&
          gitSettings().switchPolicy==prefs::SwitchPolicy::bring,__LINE__);
    restoreTopic(false);
    OptionDriver{OPT_SWITCH_LEAVE}.run(h,7);
    Driver{L"main"}.run(h,settle);
    check(desktop.version.at("branch")=="main" && rows.empty() && localView.stashes.empty(),__LINE__);
    restoreTopic(true);
    OptionDriver{OPT_SWITCH_BRING}.run(h,7);
    Driver{L"main"}.run(h,settle);
    check(dirty("main"),__LINE__);
    OptionDriver{OPT_SWITCH_ASK}.run(h,7);
    check(preferences==initial,__LINE__);
    std::cout<<"PASS blocked checkout paths, copy, cancellation, stale edit, manual and automatic stash, restore and carry"<<std::endl;
}
