struct BranchActionDriver {
    enum Action { CancelRename, Rename, Link, CompareLink, CompareLocal, CompareRemote, CopyTip, Blocked, CancelDelete, DeleteMerged } action;
    int step=0;
    ULONGLONG deadline=GetTickCount64()+16000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<BranchActionDriver*>(GetPropW(h,L"BranchActionDriver"));
        if(!self)return;
        auto dlg=pickerTestPopup(h);
        auto check=[&](bool ok,int line) {
            if(ok)return;
            std::cerr<<"Branch action failed at "<<line<<" action "<<self->action<<" step "<<self->step<<" "
                <<toUtf8(text(h,STATUS))<<" "<<toUtf8(text(dlg,INFO))<<std::endl;
            std::exit(422);
        };
        check(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        auto action=self->action;
        bool rename=action==Rename || action==CancelRename;
        bool link=action==Link || action==CompareLink;
        bool compare=action==CompareLocal || action==CompareRemote;
        auto name=action==CompareRemote?L"origin/team/sidebar":action==CompareLocal || action==CopyTip?L"unmerged":rename?L"review-old":link?L"review-new":action==Blocked?L"unmerged":L"obsolete";
        if(!self->step && GetDlgItem(dlg,PICKER_LIST)) {
            auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
            check(picker && picker->branchPanel(),__LINE__);
            set(dlg,QUERY,name);
            auto pos=picker->selectedRow(dlg);
            check(send(dlg,PICKER_LIST,LB_GETCOUNT)==1 && size_t(pos)<picker->entries.size() &&
                picker->entries.at(pos)==name,__LINE__);
            auto target=picker->branchTarget(pos);
            if(compare || action==CopyTip) {
                check(target.allows(BRANCH_COMPARE_LOCAL) && target.tracking==(action==CompareRemote) &&
                    target.allows(BRANCH_COPY_TIP),__LINE__);
                ++self->step;
                if(action==CopyTip)SendMessageW(dlg,WM_COMMAND,BRANCH_COPY_TIP,0);
                else {
                    BYTE saved[256]{},keys[256]{};keys[VK_CONTROL]=keys[VK_SHIFT]=0x80;
                    check(GetKeyboardState(saved) && SetKeyboardState(keys),__LINE__);
                    send(dlg,QUERY,WM_KEYDOWN,'B');
                    check(SetKeyboardState(saved),__LINE__);
                }
                return;
            }
            check(target.editable() && target.removable() && target.web().empty()==(!rename && !link),__LINE__);
            ++self->step;
            if(rename)send(dlg,QUERY,WM_KEYDOWN,VK_F2);
            else if(link)SendMessageW(dlg,WM_COMMAND,action==Link?BRANCH_COPY_WEB:BRANCH_COPY_COMPARE,0);
            else {
                send(dlg,QUERY,WM_KEYDOWN,VK_DOWN);
                check(GetFocus()==GetDlgItem(dlg,PICKER_LIST),__LINE__);
                send(dlg,PICKER_LIST,WM_KEYDOWN,VK_DELETE);
            }
            return;
        }
        if(self->step!=1)return;
        if(rename && GetDlgItem(dlg,NEW_BRANCH)) {
            check(text(dlg,NEW_BRANCH)==name && GetFocus()==GetDlgItem(dlg,NEW_BRANCH) &&
                !IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
            for(auto invalid:{L"main",L"REVIEW-OLD",L"saved-draft"}) {
                set(dlg,NEW_BRANCH,invalid);
                check(!IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
            }
            set(dlg,NEW_BRANCH,L"review-new");
            check(IsWindowEnabled(GetDlgItem(dlg,IDOK)) && text(dlg,INFO).find(L"origin/team/sidebar")!=std::wstring::npos &&
                snapshot(dlg,L"branch-rename-other"),__LINE__);
            ++self->step;send(dlg,action==Rename?IDOK:IDCANCEL,BM_CLICK);return;
        }
        if(GetDlgItem(dlg,BRANCH_IMPACT)) {
            bool blocked=action==Blocked;
            check(GetFocus()==GetDlgItem(dlg,IDCANCEL) && (IsWindowEnabled(GetDlgItem(dlg,IDOK))!=FALSE)==!blocked &&
                text(dlg,ROUTE_TITLE).starts_with(name) &&
                text(dlg,BRANCH_IMPACT)==(blocked?L"还有 1 个提交未合入 main":L"全部提交已合入 main") &&
                snapshot(dlg,blocked?L"branch-delete-blocked":L"branch-delete"),__LINE__);
            if(blocked) {
                SendMessageW(dlg,WM_COMMAND,IDOK,0);
                check(IsWindowVisible(dlg),__LINE__);
            }
            ++self->step;send(dlg,action==DeleteMerged?IDOK:IDCANCEL,BM_CLICK);
        }
    }
};
bool branchActionsWindows(HWND h,bool night,const auto& settle) {
    using Driver=BranchActionDriver;
    auto fail=[&](int line) {
        std::cerr<<"Branch actions window failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "
            <<desktop.version.dump()<<" "<<desktop.originBranches.dump()<<" "<<desktop.branchTips.dump()<<std::endl;
        return false;
    };
    desktop.open(h,night?"branches-dark":"branches-light");
    if(!settle() || desktop.staged!=1 || desktop.version.value("branch","")!="main")return fail(__LINE__);
    auto before=desktop.version;
    auto scope=desktop.draftKey.first;
    desktop.messages[{scope,"review-old"}].title=L"侧栏草稿";
    desktop.messages[{scope,"saved-draft"}].title=L"已有的草稿";
    set(h,LOCAL_SUMMARY,L"当前分支草稿");
    auto menu=BranchTarget{"main"}.menu(true);
    auto enabledItem=[&](int id){return !(GetMenuState(menu,id,MF_BYCOMMAND)&(MF_GRAYED|MF_DISABLED));};
    bool valid=enabledItem(BRANCH_COPY_NAME) && enabledItem(BRANCH_RENAME) && enabledItem(BRANCH_WEB) &&
        enabledItem(BRANCH_COPY_WEB) && enabledItem(BRANCH_COMPARE_WEB) && enabledItem(BRANCH_COPY_COMPARE) && !enabledItem(BRANCH_DELETE);
    DestroyMenu(menu);
    BranchTarget remote{"origin/team/sidebar",true};
    constexpr auto url="https://github.com/octo-lab/desktop/tree/team%2Fsidebar";
    if(!valid || remote.editable() || remote.removable() || remote.web()!=url || !BranchTarget{"unmerged"}.web().empty())
        return fail(__LINE__);
    constexpr auto compare="https://github.com/octo-lab/desktop/compare/team%2Fsidebar";
    if(remote.web(true)!=compare || BranchTarget{"review-old"}.web(true)!=compare ||
       BranchTarget{"unmerged"}.allows(BRANCH_COMPARE_WEB) || BranchTarget{"origin/not-found",true}.allows(BRANCH_COPY_COMPARE))
        return fail(__LINE__);
    auto branchMenu=menuEntries(h,MENU_BRANCH);
    if(std::none_of(branchMenu.begin(),branchMenu.end(),[](const MenuEntry& entry) {
        return entry.command==BRANCH_COMPARE_WEB && entry.shortcut==L"Ctrl+Shift+C" && entry.enabled;
    }))return fail(__LINE__);
    fixtureBrowserUrl.clear();
    BYTE saved[256]{},down[256]{};down[VK_CONTROL]=down[VK_SHIFT]=0x80;
    if(!GetKeyboardState(saved) || !SetKeyboardState(down))return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,'C');
    if(!SetKeyboardState(saved))return fail(__LINE__);
    MSG msg{};
    if(!PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) || msg.wParam!=BRANCH_COMPARE_WEB)return fail(__LINE__);
    DispatchMessageW(&msg);
    if(fixtureBrowserUrl!="https://github.com/octo-lab/desktop/compare/main")return fail(__LINE__);
    fixtureBrowserUrl.clear();
    auto savedTips=desktop.trackingTips;
    desktop.trackingTips.erase("origin/main");
    SendMessageW(h,WM_COMMAND,BRANCH_COMPARE_WEB,0);
    desktop.trackingTips=savedTips;
    if(!fixtureBrowserUrl.empty())return fail(__LINE__);
    auto run=[&](Driver::Action action) {
        Driver driver{action};
        if(!SetPropW(h,L"BranchActionDriver",&driver) || !SetTimer(h,131,40,Driver::tick))return false;
        SendMessageW(h,WM_COMMAND,BRANCH_PICK,0);
        bool single=action>=Driver::Link && action<=Driver::CopyTip;
        bool ok=settle() && driver.step==(single?1:2);
        KillTimer(h,131);RemovePropW(h,L"BranchActionDriver");
        return ok && desktop.version==before && desktop.staged==1 && text(h,LOCAL_SUMMARY)==L"当前分支草稿" &&
            desktop.messages.at({scope,"saved-draft"}).title==L"已有的草稿";
    };
    if(BranchTarget{"main"}.allows(BRANCH_COMPARE_LOCAL) || !remote.allows(BRANCH_COMPARE_LOCAL))return fail(__LINE__);
    for(auto action:{Driver::CompareLocal,Driver::CompareRemote}) {
        bool tracking=action==Driver::CompareRemote;
        if(!run(action) || !localLog || localView.compareRemote!=tracking || !localView.incoming ||
           localView.compare!=(tracking?"origin/team/sidebar":"unmerged") || localView.behind!=(tracking?0:1) ||
           !fixtureBrowserUrl.empty())return fail(__LINE__);
        send(h,LOCAL_CHANGES,BM_CLICK);
        if(!settle() || localLog || desktop.version!=before || desktop.staged!=1 ||
           text(h,LOCAL_SUMMARY)!=L"当前分支草稿")return fail(__LINE__);
    }
    if(!run(Driver::CancelRename) || !desktop.branchTips.contains("review-old") || !run(Driver::Rename) ||
       desktop.branchTips.contains("review-old") || desktop.messages.contains({scope,"review-old"}) ||
       !desktop.branchTips.contains("review-new") || desktop.messages.at({scope,"review-new"}).title!=L"侧栏草稿")
        return fail(__LINE__);
    for(auto action:{Driver::Link,Driver::CompareLink,Driver::CopyTip}) {
        if(!run(action) || !OpenClipboard(h))return fail(__LINE__);
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
        auto expected=action==Driver::CopyTip?BranchTarget{"unmerged"}.tip():std::string(action==Driver::Link?url:compare);
        bool linked=value && wide(expected)==value;
        if(value)GlobalUnlock(memory);
        EmptyClipboard();CloseClipboard();
        if(!linked || !fixtureBrowserUrl.empty())return fail(__LINE__);
    }
    if(!run(Driver::Blocked) || !desktop.branchTips.contains("unmerged") || !run(Driver::CancelDelete) ||
       !desktop.branchTips.contains("obsolete") || !run(Driver::DeleteMerged) || desktop.branchTips.contains("obsolete"))
        return fail(__LINE__);
    std::cout<<"PASS branch actions: rename, upstream tree and compare links, drafts, cancel, unmerged protection, local deletion"<<std::endl;
    return true;
}
