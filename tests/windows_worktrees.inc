#include "windows_worktree_details.inc"
#include "windows_worktree_source.inc"
struct WorktreeDriver {
    enum Action { Inspect,Linked,Detached,Main,Refresh,CopyBranch,CopyHead } action;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+8000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<WorktreeDriver*>(GetPropW(h,L"WorktreeDriver"));
        if(!self || self->seen)return;
        auto dlg=pickerTestPopup(h);
        auto require=[&](bool condition,int line) {
            if(condition)return;
            std::cerr<<"Worktree picker failed at "<<line<<" action "<<self->action<<" "
                     <<localView.worktrees.dump()<<std::endl;std::exit(416);
        };
        require(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==h || !IsWindowVisible(dlg) || !GetDlgItem(dlg,PICKER_LIST))return;
        auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
        require(picker && picker->trees() && picker->current>=0 && picker->current==picker->selectedRow(dlg) &&
            IsWindowVisible(picker->foldout.worktree) && send(dlg,PICKER_LIST,LB_GETCOUNT)==4 &&
            picker->headings.front()==L"主工作树" && picker->headings.at(1)==L"关联工作树",__LINE__);
        self->seen=true;
        require(std::any_of(localView.worktrees.begin(),localView.worktrees.end(),[](const Json& row){
            return row.value("locked",false) && row.contains("identity") && row.at("identity").value("branch","x").empty();
        }),__LINE__);
        if(self->action==Refresh) {send(dlg,QUERY,WM_KEYDOWN,VK_F5);return;}
        if(self->action==CopyBranch || self->action==CopyHead) {
            set(dlg,QUERY,self->action==CopyBranch?L"侧栏预览":L"inspect-copy-");
            require(send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
            SendMessageW(dlg,WM_COMMAND,self->action==CopyBranch?TREE_COPY_BRANCH:TREE_COPY_HEAD,0);return;
        }
        if(self->action==Inspect) {
            inspectTreeDetails(h,dlg,*picker,require);
            set(dlg,QUERY,L"");
            require(snapshot(h,L"foldout-worktrees"),__LINE__);
            set(dlg,QUERY,L"not-a-registered-folder");
            require(!IsWindowEnabled(GetDlgItem(dlg,IDOK)) && !IsWindowVisible(GetDlgItem(dlg,PICKER_LIST)) &&
                snapshot(dlg,L"worktrees-empty"),__LINE__);
            send(dlg,QUERY,WM_KEYDOWN,VK_ESCAPE);
            require(IsWindowVisible(dlg) && GetFocus()==GetDlgItem(dlg,QUERY) && text(dlg,QUERY).empty() &&
                picker->current==picker->selectedRow(dlg) && !IsWindowVisible(GetDlgItem(dlg,PICKER_CLEAR)),__LINE__);
            set(dlg,QUERY,L"offline-");
            require(send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
            SendMessageW(dlg,WM_COMMAND,IDOK,0);
            require(IsWindowVisible(dlg) && picker->repoTips.visible &&
                picker->repoTips.content.find(L"目录不可用")!=std::wstring::npos,__LINE__);
            set(dlg,QUERY,L"侧栏预览");
            send(dlg,QUERY,WM_KEYDOWN,VK_F1);
            require(picker->repoTips.visible && picker->repoTips.content.find(L"feature/sidebar")!=std::wstring::npos,__LINE__);
            send(dlg,QUERY,WM_KEYDOWN,VK_ESCAPE);
            require(!picker->repoTips.visible,__LINE__);
            SendMessageW(dlg,WM_COMMAND,TREE_COPY_PATH,0);return;
        }
        set(dlg,QUERY,self->action==Linked?L"feature/sidebar":self->action==Detached?L"inspect-copy-":L"atlas-");
        require(send(dlg,PICKER_LIST,LB_GETCOUNT)==1 && picker->selectedRow(dlg)>=0,__LINE__);
        if(self->action==Linked) {
            auto index=picker->selectedRow(dlg);
            auto& item=picker->items.at(index);
            RECT row{};
            require(item.match==Picker::Item::Match::Remote &&
                    send(dlg,PICKER_LIST,LB_GETITEMRECT,0,LPARAM(&row))!=LB_ERR &&
                    row.bottom-row.top==picker->rowHeight(dlg)+picker->headerHeight(dlg)+picker->matchHeight(dlg,item) &&
                    picker->hitRow(dlg,MAKELPARAM(px(dlg,35),row.bottom-2))==0 &&
                    snapshot(dlg,L"worktrees-filter"),__LINE__);
            send(dlg,QUERY,WM_KEYDOWN,VK_DOWN);
            require(GetFocus()==GetDlgItem(dlg,PICKER_LIST),__LINE__);
            send(dlg,PICKER_LIST,WM_KEYDOWN,VK_RETURN);
        } else {
            RECT r{};require(send(dlg,PICKER_LIST,LB_GETITEMRECT,0,(LPARAM)&r)!=LB_ERR,__LINE__);
            auto point=MAKELPARAM(30,r.bottom-10);
            send(dlg,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,point);
            send(dlg,PICKER_LIST,WM_LBUTTONUP,0,point);
        }
    }
};
bool worktreeWindows(HWND h,bool night,const auto& settle) {
    using Driver=WorktreeDriver;
    auto fail=[&](int line) {
        std::cerr<<"Worktree window failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "
                 <<localView.worktrees.dump()<<std::endl;return false;
    };
    auto run=[&](Driver::Action action) {
        Driver driver{action};
        if(!SetPropW(h,L"WorktreeDriver",&driver) || !SetTimer(h,125,40,Driver::tick))return false;
        SendMessageW(h,WM_COMMAND,WORKTREE_PICK,0);
        KillTimer(h,125);RemovePropW(h,L"WorktreeDriver");
        return driver.seen && settle();
    };
    auto folder=std::filesystem::absolute(night?"atlas-dark":"atlas-light");
    auto linked=std::filesystem::absolute(night?L"侧栏预览-dark":L"侧栏预览-light");
    if(IsWindowVisible(GetDlgItem(h,WORKTREE_PICK)))return fail(__LINE__);
    RECT previous{};GetWindowRect(h,&previous);
    MONITORINFO monitor{sizeof monitor};
    if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor))return fail(__LINE__);
    auto area=monitor.rcWork;
    SetWindowPos(h,nullptr,area.left,area.top,std::min<int>(960,area.right-area.left),
                 std::min<int>(680,area.bottom-area.top),SWP_NOZORDER);
    desktop.open(h,utfPath(folder));
    if(!settle() || localView.worktrees.size()!=4 || !IsWindowVisible(GetDlgItem(h,WORKTREE_PICK)) ||
       text(h,WORKTREE_PICK)!=folder.filename().wstring() || desktop.staged || rows.size()!=1)return fail(__LINE__);
    auto before=desktop.version;
    set(h,LOCAL_SUMMARY,L"主工作树的草稿");
    BYTE saved[256]{},keys[256]{};
    keys[VK_CONTROL]=keys[VK_MENU]=0x80;
    if(!GetKeyboardState(saved) || !SetKeyboardState(keys))return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,'W');
    if(!SetKeyboardState(saved))return fail(__LINE__);
    auto posted=[&] {
        MSG message{};
        return PeekMessageW(&message,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && LOWORD(message.wParam)==WORKTREE_PICK;
    };
    if(!posted() || !run(Driver::Refresh) || !posted() || !run(Driver::Inspect) || !OpenClipboard(h))return fail(__LINE__);
    auto memory=GetClipboardData(CF_UNICODETEXT);
    auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
    bool ok=value && std::filesystem::equivalent(std::filesystem::path(value),linked);
    if(value)GlobalUnlock(memory);
    EmptyClipboard();CloseClipboard();
    auto copied=[&](Driver::Action action,const std::wstring& expected) {
        if(!run(action) || !OpenClipboard(h))return false;
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto ptr=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool same=ptr && expected==ptr;
        if(ptr)GlobalUnlock(data);
        EmptyClipboard();CloseClipboard();
        return same && desktop.version==before && text(h,LOCAL_SUMMARY)==L"主工作树的草稿";
    };
    if(!ok || !copied(Driver::CopyBranch,L"feature/sidebar") ||
       !copied(Driver::CopyHead,wide(before.value("head",""))))return fail(__LINE__);
    if(!run(Driver::Linked) || desktop.version.at("branch")!="feature/sidebar" ||
       desktop.staged!=1 || rows.size()!=1 || !text(h,LOCAL_SUMMARY).empty() ||
       text(h,WORKTREE_PICK)!=linked.filename().wstring())return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"仅留在侧栏分支");
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"worktrees-compact") || !run(Driver::Detached) || !localView.detached ||
       desktop.version.at("head")!=before.at("head") || !rows.empty())return fail(__LINE__);
    SetWindowPos(h,nullptr,previous.left,previous.top,previous.right-previous.left,previous.bottom-previous.top,SWP_NOZORDER);
    if(!run(Driver::Main) || desktop.version!=before || text(h,LOCAL_SUMMARY)!=L"主工作树的草稿" ||
       !run(Driver::Linked) || text(h,LOCAL_SUMMARY)!=L"仅留在侧栏分支" || !run(Driver::Main))return fail(__LINE__);
    std::cout<<"PASS worktree picker, detached HEAD, missing folder and independent drafts"<<std::endl;
    return true;
}

struct RenameTreeDriver {
    int attempt=0,step=0;
    std::wstring initial,target;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<RenameTreeDriver*>(GetPropW(h,L"RenameTreeDriver"));
        if(!self)return;
        auto dlg=pickerTestPopup(h);
        auto check=[&](bool ok,int line) {
            if(ok)return;
            std::cerr<<"Rename worktree failed at "<<line<<" attempt "<<self->attempt<<" step "<<self->step<<" "
                     <<toUtf8(text(dlg,INFO))<<" "<<toUtf8(text(h,STATUS))<<std::endl;std::exit(419);
        };
        check(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        if(!self->step && GetDlgItem(dlg,PICKER_LIST)) {
            ++self->step;
            for(auto query:{L"atlas-",L"offline-",L"inspect-copy-"}) {
                set(dlg,QUERY,query);
                check(send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
                SendMessageW(dlg,WM_COMMAND,TREE_RENAME,0);
                check(IsWindowVisible(dlg),__LINE__);
            }
            set(dlg,QUERY,L"feature/sidebar");
            check(send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
            if(self->attempt==1)SendMessageW(dlg,WM_COMMAND,TREE_RENAME,0);
            else send(dlg,QUERY,WM_KEYDOWN,VK_F2);
            return;
        }
        if(!GetDlgItem(dlg,REPO_NAME))return;
        auto form=reinterpret_cast<RenameTreeForm*>(GetWindowLongPtrW(dlg,DWLP_USER));
        if(!form || form->pending || form->task.valid() || form->writing)return;
        auto ready=IsWindowEnabled(GetDlgItem(dlg,IDOK));
        if(self->step==1) {
            check(!ready && text(dlg,REPO_NAME)==self->initial && text(dlg,REPO_GUIDE)==L"feature/sidebar",__LINE__);
            ++self->step;set(dlg,REPO_NAME,L"../other");return;
        }
        if(self->step==2) {
            check(!ready && form->error && snapshot(dlg,L"worktree-rename-invalid"),__LINE__);
            ++self->step;set(dlg,REPO_NAME,self->target);return;
        }
        check(self->step==3 && ready && text(dlg,REPO_LOCATION).ends_with(self->target) &&
              snapshot(dlg,L"worktree-rename"),__LINE__);
        ++self->step;send(dlg,self->attempt?IDOK:IDCANCEL,BM_CLICK);
    }
};
bool renameTreeWindows(HWND h,bool night,const auto& settle) {
    auto fail=[&](int line) {
        std::cerr<<"Rename worktree window failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "
                 <<localView.worktrees.dump()<<std::endl;return false;
    };
    auto suffix=night?L"-dark":L"-light";
    auto findTree=[]()->Json {
        for(auto& row:localView.worktrees)if(row.contains("identity") &&
            row.at("identity").value("branch","")=="feature/sidebar")return row;
        return nullptr;
    };
    auto main=desktop.path;
    auto original=findTree().value("path","");
    if(!repoLibrary.contains(original) || !editLibrary(h,[&](auto& list){list.aliases[original]="侧栏";}))return fail(__LINE__);
    for(int attempt=0;attempt<3;++attempt) {
        auto before=desktop.version;
        auto old=findTree().value("path","");
        RenameTreeDriver driver{attempt,0,folderName(old),std::wstring(attempt==2?L"侧栏校对":L"侧栏开发")+suffix};
        auto dest=std::filesystem::u8path(old).parent_path()/driver.target;
        if(!SetPropW(h,L"RenameTreeDriver",&driver) || !SetTimer(h,128,40,RenameTreeDriver::tick))return fail(__LINE__);
        SendMessageW(h,WM_COMMAND,WORKTREE_PICK,0);
        KillTimer(h,128);RemovePropW(h,L"RenameTreeDriver");
        if(!settle() || driver.step!=4 || desktop.version!=before || localView.worktrees.size()!=4)return fail(__LINE__);
        if(!attempt) {
            if(std::filesystem::exists(dest) || !repoLibrary.contains(old) || !std::filesystem::exists(wide(old)))return fail(__LINE__);
            continue;
        }
        auto tree=findTree();
        if(tree.is_null() || tree.at("path")!=utfPath(dest) || std::filesystem::exists(wide(old)) ||
           !std::filesystem::exists(dest/L"layout.txt") || repoLibrary.contains(old) ||
           repositoryTitle(utfPath(dest))!=L"侧栏")return fail(__LINE__);
        if(attempt==1) {
            if(desktop.path!=main || text(h,LOCAL_SUMMARY)!=L"主工作树的草稿")return fail(__LINE__);
            desktop.switchTree(h,tree);
        }
        if(!settle() || desktop.path!=utfPath(dest) || desktop.staged!=1 ||
           text(h,LOCAL_SUMMARY)!=L"仅留在侧栏分支" || text(h,WORKTREE_PICK)!=driver.target)return fail(__LINE__);
    }
    desktop.switchTree(h,localView.worktrees.front());
    if(!settle() || desktop.path!=main || text(h,LOCAL_SUMMARY)!=L"主工作树的草稿")return fail(__LINE__);
    std::cout<<"PASS rename worktree, current and inactive, locked and missing rows, alias and drafts"<<std::endl;
    return true;
}

struct CreateTreeDriver {
    int entry=0,step=0;
    std::wstring name;
    ULONGLONG deadline=GetTickCount64()+14000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CreateTreeDriver*>(GetPropW(h,L"CreateTreeDriver"));
        if(!self)return;
        auto dlg=pickerTestPopup(h);
        auto require=[&](bool ok,int line) {
            if(ok)return;
            std::cerr<<"Create worktree failed at "<<line<<", entry "<<self->entry<<", step "<<self->step
                     <<" "<<toUtf8(text(dlg,INFO))<<" "<<toUtf8(text(h,STATUS))<<std::endl;
            std::exit(417);
        };
        require(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        if(GetDlgItem(dlg,PICKER_LIST) && !self->step) {
            self->step=1;
            if(self->entry==0) {
                set(dlg,QUERY,L"feature/layout");
                require(send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
                SendMessageW(dlg,WM_COMMAND,TREE_NEW,0);
            } else {
                require(text(dlg,PICKER_ADD)==L"新建工作树…" && IsWindowEnabled(GetDlgItem(dlg,PICKER_ADD)),__LINE__);
                send(dlg,PICKER_ADD,BM_CLICK);
            }
            return;
        }
        if(!GetDlgItem(dlg,TREE_BRANCHES))return;
        auto form=reinterpret_cast<WorktreeForm*>(GetWindowLongPtrW(dlg,DWLP_USER));
        if(!form || form->writing || form->pending || form->task.valid())return;
        bool ready=IsWindowEnabled(GetDlgItem(dlg,IDOK))!=FALSE;
        if(!self->entry) {
            require(self->step==1 && ready && text(dlg,NEW_BRANCH)==L"feature/layout" &&
                    text(dlg,REPO_NAME).ends_with(L"-feature-layout") && form->request.at("mode")=="local" &&
                    snapshot(dlg,L"worktree-existing"),__LINE__);
            self->step=5;send(dlg,IDCANCEL,BM_CLICK);return;
        }
        if(self->step==1) {
            require(!ready,__LINE__);self->step=2;
            set(dlg,REPO_NAME,self->name);set(dlg,NEW_BRANCH,L"main");return;
        }
        if(self->step==2) {
            require(!ready && form->error && snapshot(dlg,L"worktree-occupied"),__LINE__);
            self->step=3;set(dlg,NEW_BRANCH,L"");return;
        }
        if(self->step==3) {
            require(ready && form->request.at("mode")=="new" && text(dlg,REPO_LOCATION).ends_with(self->name) &&
                    snapshot(dlg,L"worktree-create"),__LINE__);
            if(self->entry==1){self->step=5;send(dlg,IDCANCEL,BM_CLICK);return;}
            self->step=4;send(dlg,IDOK,BM_CLICK);return;
        }
        require(false,__LINE__);
    }
};
bool createTreeWindows(HWND h,bool night,const auto& settle) {
    auto fail=[&](int line){
        std::cerr<<"New checkout failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "<<desktop.version.dump()<<std::endl;
        return false;
    };
    worktreeSourceWindows(h,night,settle);
    auto main=std::filesystem::absolute(night?"grove-dark":"grove-light");
    auto copy=std::filesystem::absolute(night?L"布局预览-dark":L"布局预览-light");
    desktop.open(h,utfPath(main));
    if(!settle() || desktop.staged!=1 || localView.worktrees.size()!=1)return fail(__LINE__);
    auto before=desktop.version;
    set(h,LOCAL_SUMMARY,L"新工作树创建前的草稿");
    for(int entry=0;entry<3;++entry) {
        CreateTreeDriver driver{entry,entry==2?1:0,copy.filename().wstring()};
        if(!SetPropW(h,L"CreateTreeDriver",&driver) || !SetTimer(h,126,40,CreateTreeDriver::tick))return fail(__LINE__);
        if(entry==2) {
            BYTE previous[256]{},keys[256]{};keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
            if(!GetKeyboardState(previous) || !SetKeyboardState(keys))return fail(__LINE__);
            send(h,ITEMS,WM_KEYDOWN,'W');
            MSG cmd{};
            if(!SetKeyboardState(previous) || !PeekMessageW(&cmd,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) ||
               LOWORD(cmd.wParam)!=TREE_NEW)return fail(__LINE__);
            DispatchMessageW(&cmd);
        } else SendMessageW(h,WM_COMMAND,entry==0?BRANCH_PICK:WORKTREE_PICK,0);
        KillTimer(h,126);RemovePropW(h,L"CreateTreeDriver");
        if(!settle() || driver.step!=(entry==2?4:5))return fail(__LINE__);
        if(entry!=2 && (std::filesystem::exists(copy) || desktop.version!=before || localView.worktrees.size()!=1))
            return fail(__LINE__);
    }
    if(!std::filesystem::equivalent(copy,std::filesystem::u8path(desktop.path)) || desktop.version.at("head")!=before.at("head") ||
       desktop.version.at("branch")!=utfPath(copy.filename()) || !rows.empty() || !text(h,LOCAL_SUMMARY).empty() ||
       localView.worktrees.size()!=2 || !localView.worktrees.front().value("main",false))return fail(__LINE__);
    desktop.switchTree(h,localView.worktrees.front());
    if(!settle() || desktop.version!=before || text(h,LOCAL_SUMMARY)!=L"新工作树创建前的草稿" || desktop.staged!=1)return fail(__LINE__);
    std::cout<<"PASS create worktree, branch prefill, cancellation, shortcut and return to staged draft"<<std::endl;
    return true;
}
