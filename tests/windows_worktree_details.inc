// Drive real modal controls and read Git status from the four Actions checkouts.
void inspectTreeDetails(HWND h,HWND dlg,Picker& picker,const auto& check) {
    auto& card=picker.repoTips;
    auto& status=picker.status;
    auto has=[&](const std::wstring& s){return card.content.find(s)!=std::wstring::npos;};
    auto finish=[&] {
        for(int i=0;i<500 && status.ticking;++i) {
            SendMessageW(dlg,WM_TIMER,RepositoryStatus::timer,0);Sleep(5);
        }
        check(!status.ticking && status.pending==-1 && !repositoryReader.task.valid(),__LINE__);
    };
    auto menuState=[&](bool branch,bool head) {
        auto menu=picker.treeMenu(picker.selectedRow(dlg));
        auto enabled=[&](int id) {
            auto flags=GetMenuState(menu,id,MF_BYCOMMAND);
            check(flags!=UINT(-1),__LINE__);
            return !(flags&MF_GRAYED);
        };
        check(menu && enabled(TREE_COPY_PATH) && enabled(TREE_COPY_BRANCH)==branch &&
              enabled(TREE_COPY_HEAD)==head,__LINE__);
        DestroyMenu(menu);
    };
    auto sha=wide(desktop.version.value("head",""));
    auto initial=GetFocus();
    auto previous=std::exchange(preferences.repositoryIndicators,false);
    RECT area{};
    check(send(dlg,PICKER_LIST,LB_GETITEMRECT,0,LPARAM(&area))!=LB_ERR,__LINE__);
    auto point=MAKELPARAM(px(dlg,28),area.bottom-px(dlg,10));
    send(dlg,PICKER_LIST,WM_MOUSEMOVE,0,point);
    send(dlg,PICKER_LIST,WM_MOUSEHOVER,0,point);
    check(card.visible && card.current && !card.keyboard && has(L"按 F1") && !status.ticking,__LINE__);
    send(dlg,QUERY,WM_KEYDOWN,VK_F1);
    check(card.keyboard && card.current && status.ticking && has(L"正在读取") && GetFocus()==initial,__LINE__);
    finish();
    check(card.card && IsWindowVisible(card.card) && has(L"1 个文件有改动") && has(sha) &&
        has(L"主工作树") && snapshot(card.card,L"worktree-details-current"),__LINE__);
    std::wstring rendered;
    for(const auto& line:card.lines)if(line.field<card.fields.size() && card.fields.at(line.field).icon==LOG_COPY) {
        check(line.value.size()>=8,__LINE__);
        rendered+=line.value;
    }
    check(rendered==sha,__LINE__);
    send(dlg,QUERY,WM_KEYDOWN,VK_DOWN);
    send(dlg,PICKER_LIST,WM_KEYDOWN,VK_DOWN);
    check(card.keyboard && !card.current && card.index==1 && has(L"分离 HEAD") && has(L"已锁定"),__LINE__);
    finish();menuState(false,true);
    check(has(sha) && has(L"工作区干净") && snapshot(card.card,L"worktree-details-detached"),__LINE__);
    send(dlg,PICKER_LIST,WM_KEYDOWN,VK_F1);
    check(!card.visible && !card.keyboard && IsWindowVisible(dlg),__LINE__);
    preferences.repositoryIndicators=previous;
    set(dlg,QUERY,sha.substr(0,12));
    check(send(dlg,PICKER_LIST,LB_GETCOUNT)==3 && !card.visible &&
        picker.items.at(picker.selectedRow(dlg)).match==Picker::Item::Match::Commit &&
        snapshot(dlg,L"worktrees-match-head"),__LINE__);
    for(int i=0;i<3;++i) {
        auto length=send(dlg,PICKER_LIST,LB_GETTEXTLEN,i);
        check(length>0 && length<4096,__LINE__);
        std::wstring name(size_t(length)+1,L'\0');
        check(send(dlg,PICKER_LIST,LB_GETTEXT,i,LPARAM(name.data()))==length &&
              name.find(sha)!=name.npos,__LINE__);
    }
    set(dlg,QUERY,sha);
    check(send(dlg,PICKER_LIST,LB_GETCOUNT)==3 && !card.visible,__LINE__);
    set(dlg,QUERY,L"offline-");
    auto serial=repositoryReader.serial;
    SendMessageW(dlg,WM_COMMAND,IDOK,0);
    check(card.keyboard && card.visible,__LINE__);
    check(has(L"目录不可用") && has(L"archive") && !has(sha),__LINE__);
    check(!status.ticking && repositoryReader.serial==serial && snapshot(card.card,L"worktree-details-missing"),__LINE__);
    menuState(false,false);
    SendMessageW(dlg,WM_COMMAND,TREE_COPY_HEAD,0);
    check(picker.choice==-1 && IsWindowVisible(dlg),__LINE__);
    set(dlg,QUERY,L"侧栏预览");
    auto linked=picker.selectedRow(dlg);
    check(linked>=0 && status.values.at(linked).is_null(),__LINE__);
    preferences.repositoryIndicators=true;
    send(dlg,PICKER_LIST,WM_MOUSELEAVE);
    check(send(dlg,PICKER_LIST,LB_GETITEMRECT,0,LPARAM(&area))!=LB_ERR,__LINE__);
    point=MAKELPARAM(px(dlg,28),area.bottom-px(dlg,10));
    send(dlg,PICKER_LIST,WM_MOUSEMOVE,0,point);
    send(dlg,PICKER_LIST,WM_MOUSEHOVER,0,point);
    check(!card.keyboard && status.ticking && has(L"feature/sidebar"),__LINE__);
    finish();
    preferences.repositoryIndicators=previous;
    check(has(L"1 个文件有改动") && has(sha) && snapshot(card.card,L"worktree-details-linked") &&
        snapshot(h,L"foldout-worktree-details"),__LINE__);
    menuState(true,true);
    send(dlg,PICKER_LIST,WM_MOUSELEAVE);
    check(!card.visible,__LINE__);
    auto saved=localView.worktrees.at(linked);
    localView.worktrees.at(linked)["identity"]["head"]="changed";
    SendMessageW(dlg,WM_COMMAND,TREE_COPY_BRANCH,0);
    check(!picker.treeMenu(linked) && picker.choice==-1 && IsWindowVisible(dlg),__LINE__);
    localView.worktrees.at(linked)=saved;
    send(dlg,QUERY,WM_KEYDOWN,VK_F1);
    check(card.keyboard && has(L"feature/sidebar") && !status.ticking,__LINE__);
    send(dlg,QUERY,WM_KEYDOWN,VK_ESCAPE);
    check(!card.visible && IsWindowVisible(dlg),__LINE__);
    std::cout<<"PASS worktree details, focused navigation, on-demand status, missing checkout, SHA filter and stale commands"<<std::endl;
}
