// Exercise the repair and confirmation dialogs with the same driver used by
// the real public HTTPS clone. Only the themed tests simulate the transfer.
struct RecloneDriver {
    enum Mode { Cancel, Retry, Stale, Public } mode;
    std::string path,repo;
    std::filesystem::path alternate;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+18000;
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Reclone failed at "<<line<<std::endl;std::exit(496);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto s=reinterpret_cast<RecloneDriver*>(GetPropW(owner,L"RecloneDriver"));
        if(!s)return;
        check(GetTickCount64()<s->deadline,__LINE__);
        auto h=pickerTestPopup(owner);
        if(!h || h==owner || !IsWindowVisible(h))return;
        if(GetDlgItem(h,PICKER_LIST)) {
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
            if(!s->step) {
                ++s->step;set(h,QUERY,wide(s->path));SendMessageW(h,WM_COMMAND,RELOAD,0);return;
            }
            int index=picker->selectedRow(h);
            check(s->step==1 && size_t(index)<picker->entries.size() && picker->entries[index]==wide(s->path),__LINE__);
            if(!picker->status.unavailable(index))return;
            auto menu=RepositoryMenu{s->path}.build(false,true);
            check(GetMenuState(menu,LIB_LOCATE,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
            DestroyMenu(menu);++s->step;
            SendMessageW(h,WM_COMMAND,s->mode==Cancel?LIB_LOCATE:IDOK,0);return;
        }
        if(GetDlgItem(h,LIB_RETRY)) {
            auto form=reinterpret_cast<LocalFolder*>(GetWindowLongPtrW(h,DWLP_USER));
            if(form->due || form->inspection.valid())return;
            check(s->step==2 && form->original==s->path && form->kind=="unavailable" &&
                IsWindowVisible(GetDlgItem(h,LIB_RECLONE)) && IsWindowEnabled(GetDlgItem(h,LIB_RECLONE)) &&
                text(h,LIB_REMOTE).find(wide(s->repo))!=std::wstring::npos,__LINE__);
            if(s->mode==Cancel)check(snapshot(h,L"repository-recover"),__LINE__);
            ++s->step;send(h,LIB_RECLONE,BM_CLICK);return;
        }
        if(!GetDlgItem(h,CLONE_TARGET))return;
        auto form=reinterpret_cast<CloneForm*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!form || form->due || form->checking.valid())return;
        check(form->recovery && form->recovery->repo==s->repo && !form->catalog.valid() &&
            text(h,CLONE_SOURCE)==L"https://github.com/"+wide(s->repo)+L".git" && !GetDlgItem(h,CLONE_ACCOUNT),__LINE__);
        if(s->step==3) {
            check(form->valid && form->job.path==s->path && form->job.query.at("repo")==s->repo &&
                IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            if(s->mode==Public) {
                check(form->job.account.empty() && selected<0,__LINE__);
                ++s->step;send(h,IDOK,BM_CLICK);return;
            }
            check(text(h,REPO_GUIDE).find(L"SOCKS5")!=std::wstring::npos && form->job.account==accounts.at(0),__LINE__);
            if(s->mode==Cancel) {
                check(snapshot(h,L"repository-reclone"),__LINE__);
                ++s->step;send(h,IDCANCEL,BM_CLICK);return;
            }
            if(s->mode==Stale) {
                auto saved=accounts.at(0);
                accounts.at(0)["port"]=2080;
                send(h,IDOK,BM_CLICK);
                accounts.at(0)=saved;
                check(!IsWindowEnabled(GetDlgItem(h,IDOK)) && text(h,INFO).find(L"已变化")!=std::wstring::npos,__LINE__);
                ++s->step;send(h,IDCANCEL,BM_CLICK);return;
            }
            set(h,CLONE_TARGET,wide(desktop.path));
            check(!form->valid && form->job.path.empty() && text(h,INFO).find(L"已登记")!=std::wstring::npos,__LINE__);
            set(h,CLONE_TARGET,s->alternate.wstring());++s->step;return;
        }
        if(s->step==4) {
            check(!form->valid && !form->suggestion.target.empty() && text(h,INFO).find(L"已存在")!=std::wstring::npos &&
                snapshot(h,L"repository-reclone-occupied"),__LINE__);
            s->alternate=form->suggestion.target;
            ++s->step;send(h,REPO_ALTERNATIVE,BM_CLICK);return;
        }
        check(s->step==5 && form->valid && form->job.path==utfPath(s->alternate),__LINE__);
        ++s->step;send(h,IDOK,BM_CLICK);
    }
    void run(HWND h) {
        check(SetPropW(h,L"RecloneDriver",this) && SetTimer(h,246,40,tick),__LINE__);
        if(mode==Public){step=2;desktop.promptFolder(h,path,path);}
        else pickLocal(h,REPOSITORY);
        KillTimer(h,246);RemovePropW(h,L"RecloneDriver");
        check(step==(mode==Retry?6:4),__LINE__);
    }
};
void recloneWindows(HWND h) {
    using Driver=RecloneDriver;
    auto check=Driver::check;
    auto original=repoLibrary;
    auto path=utfPath(std::filesystem::absolute(L"missing-design"));
    std::string repo="design/example";
    auto draft=desktop.draft(h);
    auto working=desktop.path;
    check(selected==0 && localMode && repoLibrary.contains(working),__LINE__);
    repoLibrary.remember(path,{{"repo",repo}});
    repoLibrary.aliases[path]="设计原型";
    repoLibrary.setParent(path,repo,nullptr,{{"repo","team/prototypes"},{"branch","main"},{"id","203"},{"originId","201"}});
    auto before=repoLibrary;
    cloning.simulate=true;
    for(auto mode:{Driver::Cancel,Driver::Stale,Driver::Retry}) {
        Driver driver{mode,path,repo,std::filesystem::absolute(L"sample-desktop/src")};
        driver.run(h);
        if(mode==Driver::Retry) {
            check(cloning.job && cloning.recovery && cloning.job->query.at("repo")==repo &&
                cloning.job->path==utfPath(driver.alternate) && cloning.job->account==accounts.at(0),__LINE__);
            cloning.response.set_value({{"ok",false},{"error","网络中断"}});
            SendMessageW(h,WM_TIMER,1,0);
            check(cloning.failed(),__LINE__);
            send(h,CLONE_RETRY,BM_CLICK);
            check(cloning.job && cloning.job->task.valid() && cloning.job->path==utfPath(driver.alternate),__LINE__);
            send(h,CLONE_CANCEL,BM_CLICK);
            cloning.response.set_value({{"ok",false},{"error","取消"}});
            SendMessageW(h,WM_TIMER,1,0);
            check(!std::filesystem::exists(driver.alternate),__LINE__);
        }
        check(!cloning.job && !cloning.recovery && !desktop.recloned && !desktop.task.valid() && repoLibrary==before &&
            selected==0 && desktop.path==working && desktop.draft(h)==draft && !std::filesystem::exists(wide(path)),__LINE__);
    }
    cloning.simulate=false;
    repoLibrary=std::move(original);
    std::cout<<"PASS reclone dialogs, filtered unavailable row, fork origin, occupied path, proxy change, retry and cancellation"<<std::endl;
}
bool publicReclone(HWND h,const std::filesystem::path& target) {
    auto check=RecloneDriver::check;
    auto path=utfPath(target),repo=desktop.origin.value("repo","");
    auto previous=desktop.checkout;
    auto moved=target.parent_path()/L"public-clone-preserved";
    check(previous.is_object() && !std::filesystem::exists(moved) && selected<0 && !cloning.simulate,__LINE__);
    repoLibrary.aliases[path]="恢复测试";
    repoLibrary.setPushAfterCommit(path,repo,previous,true);
    {std::ofstream marker(target/L"local-only.txt");marker<<"keep";}
    std::filesystem::rename(target,moved);
    RecloneDriver driver{RecloneDriver::Public,path,repo};
    driver.run(h);
    check(cloning.job && cloning.recovery && cloning.job->path==path && cloning.job->account.empty(),__LINE__);
    auto end=GetTickCount64()+90000;
    while((cloning.job || desktop.task.valid()) && GetTickCount64()<end) {
        pumpFixturePaint();SendMessageW(h,WM_TIMER,1,0);
        if(cloning.failed()){std::cerr<<"Public reclone did not finish"<<std::endl;return false;}
        Sleep(20);
    }
    std::string marker;std::ifstream(moved/L"local-only.txt")>>marker;
    check(!cloning.job && !desktop.task.valid() && !desktop.recloned && desktop.path==path && desktop.checkout.is_object() &&
        desktop.checkout!=previous && desktop.origin.value("repo","")==repo && selected<0 && rows.empty() &&
        text(h,REPOSITORY)==L"恢复测试" && repoLibrary.lastOpened(path) && !repoLibrary.fetchCheckouts.contains(path) &&
        !repoLibrary.pushCheckouts.contains(path) && marker=="keep" && !std::filesystem::exists(target/L"local-only.txt"),__LINE__);
    std::cout<<"PASS anonymous HTTPS reclone through Win32, preserved old files, alias and reset checkout options"<<std::endl;
    return true;
}
