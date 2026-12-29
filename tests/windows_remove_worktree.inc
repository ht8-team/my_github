struct ArchiveTreeDriver {
    enum Route { Cancel, Remove, Missing, Restore, RestoreMissing } route;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+16000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<ArchiveTreeDriver*>(GetPropW(h,L"ArchiveTreeDriver"));
        if(!self)return;
        auto dlg=pickerTestPopup(h);
        auto check=[&](bool ok,int line) {
            if(ok)return;
            std::cerr<<"Archive worktree failed at "<<line<<" route "<<self->route<<" step "<<self->step
                     <<" "<<toUtf8(text(dlg,INFO))<<" "<<toUtf8(text(h,STATUS))<<std::endl;std::exit(420);
        };
        check(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        if(!self->step && GetDlgItem(dlg,PICKER_LIST)) {
            ++self->step;
            for(auto query:{L"atlas-",L"inspect-copy-"}) {
                set(dlg,QUERY,query);check(send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
                SendMessageW(dlg,WM_COMMAND,TREE_REMOVE,0);check(IsWindowVisible(dlg),__LINE__);
            }
            set(dlg,QUERY,self->route==Missing?L"offline-":L"feature/sidebar");
            check(send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
            if(self->route==Remove) {
                send(dlg,QUERY,WM_KEYDOWN,VK_DOWN);
                send(dlg,PICKER_LIST,WM_KEYDOWN,VK_DELETE);
            } else SendMessageW(dlg,WM_COMMAND,TREE_REMOVE,0);
            return;
        }
        if(!GetDlgItem(dlg,TREE_INCLUDE))return;
        auto form=reinterpret_cast<ArchiveTreeForm*>(GetWindowLongPtrW(dlg,DWLP_USER));
        if(!form || form->task.valid() || form->writing)return;
        auto ready=[&]{return IsWindowEnabled(GetDlgItem(dlg,IDOK));};
        check(!form->error && form->request.contains("plan"),__LINE__);
        if(form->restore) {
            check(ready() && !form->dirty && IsWindowVisible(GetDlgItem(dlg,TREE_ARCHIVES)),__LINE__);
            if(self->route==Restore && !self->step) {
                check(send(dlg,TREE_ARCHIVES,CB_GETCOUNT)==2 && text(dlg,IDOK)==L"恢复记录",__LINE__);
                ++self->step;
                send(dlg,TREE_ARCHIVES,CB_SETCURSEL,1);
                SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(TREE_ARCHIVES,CBN_SELCHANGE),0);return;
            }
            check(text(dlg,IDOK)==(self->route==Restore?L"恢复工作树":L"恢复记录") &&
                snapshot(dlg,self->route==Restore?L"worktree-restore":L"worktree-restore-missing"),__LINE__);
        } else if(self->route==Missing) {
            check(ready() && !form->dirty && text(dlg,IDOK)==L"移除记录" &&
                snapshot(dlg,L"worktree-remove-missing"),__LINE__);
        } else {
            check(!ready() && form->dirty && IsWindowVisible(GetDlgItem(dlg,TREE_INCLUDE)) &&
                  text(dlg,TREE_STATE).find(L"feature/sidebar")!=std::wstring::npos,__LINE__);
            send(dlg,IDOK,BM_CLICK);check(!form->writing,__LINE__);
            send(dlg,TREE_INCLUDE,BM_CLICK);check(ready(),__LINE__);
            check(snapshot(dlg,self->route==Remove?L"worktree-remove-current":L"worktree-remove"),__LINE__);
        }
        self->step=2;send(dlg,self->route==Cancel?IDCANCEL:IDOK,BM_CLICK);
    }
};
bool archiveTreeWindows(HWND h,const auto& settle) {
    using Driver=ArchiveTreeDriver;
    auto fail=[&](int line) {
        std::cerr<<"Archive worktree window failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "
                 <<localView.worktrees.dump()<<std::endl;return false;
    };
    auto run=[&](Driver::Route route){
        Driver driver{route};
        if(!SetPropW(h,L"ArchiveTreeDriver",&driver) || !SetTimer(h,129,40,Driver::tick))return false;
        SendMessageW(h,WM_COMMAND,route==Driver::Restore || route==Driver::RestoreMissing?TREE_RESTORE:WORKTREE_PICK,0);
        KillTimer(h,129);RemovePropW(h,L"ArchiveTreeDriver");
        return driver.step==2 && settle();
    };
    Json linked;
    for(const auto& item:localView.worktrees)
        if(item.contains("identity") && item.at("identity").value("branch","")=="feature/sidebar")linked=item;
    if(!linked.is_object() || hasTreeArchives())return fail(__LINE__);
    auto path=linked.value("path",""),main=desktop.path;
    auto original=desktop.version;
    if(!run(Driver::Cancel) || !std::filesystem::exists(wide(path)) || hasTreeArchives())return fail(__LINE__);
    desktop.switchTree(h,linked);
    if(!settle() || desktop.staged!=1 || text(h,LOCAL_SUMMARY)!=L"仅留在侧栏分支")return fail(__LINE__);
    auto before=desktop.version;
    if(!run(Driver::Remove) || !hasTreeArchives() || desktop.path!=main || desktop.version!=original ||
       text(h,LOCAL_SUMMARY)!=L"主工作树的草稿" || repoLibrary.contains(path) || std::filesystem::exists(wide(path)) ||
       localView.worktrees.size()!=3)return fail(__LINE__);
    if(!run(Driver::Missing) || localView.worktrees.size()!=2 || !run(Driver::Restore) ||
       !std::filesystem::exists(wide(path)) || repositoryTitle(path)!=L"侧栏" || localView.worktrees.size()!=3 ||
       !run(Driver::RestoreMissing) || hasTreeArchives() || localView.worktrees.size()!=4 || desktop.path!=main)return fail(__LINE__);
    desktop.switchTree(h,linked);
    if(!settle() || desktop.version!=before || desktop.staged!=1 || text(h,LOCAL_SUMMARY)!=L"仅留在侧栏分支")return fail(__LINE__);
    desktop.switchTree(h,localView.worktrees.front());
    if(!settle() || desktop.version!=original || text(h,LOCAL_SUMMARY)!=L"主工作树的草稿")return fail(__LINE__);
    std::cout<<"PASS archive worktree, dirty confirmation, current fallback, missing registration and restore"<<std::endl;
    return true;
}
