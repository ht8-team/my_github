// Part of Picker. Bind commands and background reads to the original Git
// registration, even if a filtered row or the active workspace changes.
Json treeRows;
unsigned treePage=generation,treeRevision=desktop.revision;
bool matchesTree(int index) const {
    return trees() && localMode && treePage==generation && treeRevision==desktop.revision &&
        status.owner==recentOwner() && size_t(index)<treeRows.size() && size_t(index)<localView.worktrees.size() &&
        treeRows.at(index)==localView.worktrees.at(index) && size_t(index)<entries.size() &&
        entries.at(index)==wide(treeRows.at(index).value("path",""));
}
static std::wstring treeCopy(const Json& tree,int command) {
    if(command==TREE_COPY_NAME)return folderName(tree.value("path",""));
    if(command==TREE_COPY_PATH)return wide(tree.value("path",""));
    if(!tree.contains("identity"))return {};
    if(command==TREE_COPY_BRANCH)return wide(tree.at("identity").value("branch",""));
    if(command==TREE_COPY_HEAD)return wide(tree.at("identity").value("head",""));
    return {};
}
HMENU treeMenu(int index) const {
    if(!matchesTree(index))return nullptr;
    const auto& tree=treeRows.at(index);
    auto menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING,TREE_REFRESH,L"刷新工作树列表\tF5");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|(canRenameTree(tree)?0:MF_GRAYED),TREE_RENAME,L"重命名…\tF2");
    AppendMenuW(menu,MF_STRING,TREE_COPY_NAME,L"复制工作树名称");
    AppendMenuW(menu,MF_STRING,TREE_COPY_PATH,L"复制工作树路径\tCtrl+C");
    for(int command:{TREE_COPY_BRANCH,TREE_COPY_HEAD}) {
        bool allow=!status.unavailable(index) && !treeCopy(tree,command).empty();
        AppendMenuW(menu,MF_STRING|(allow?0:MF_GRAYED),command,
            command==TREE_COPY_BRANCH?L"复制分支名":L"复制提交 SHA");
    }
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|(canRemoveTree(tree)?0:MF_GRAYED),TREE_REMOVE,
        tree.contains("missingTree")?L"移除缺失的工作树…\tDel":L"移除工作树…\tDel");
    if(hasTreeArchives())AppendMenuW(menu,MF_STRING,TREE_RESTORE,L"恢复已移除的工作树…");
    return menu;
}
void showTreeDetails(HWND h,int index,int row,RECT rect,bool keys) {
    if(!matchesTree(index)){repoTips.clear();return;}
    const auto& tree=treeRows.at(index);
    auto& card=repoTips;
    card.begin(items.at(index).title,index==current,WORKTREE_PICK,L"当前工作树");
    card.add(LOCAL_OPEN,L"路径",entries.at(index),ink);
    auto kind=items.at(index).group;
    if(tree.value("locked",false))kind+=L"    ·    已锁定";
    card.add(WORKTREE_PICK,L"类型",kind,muted);
    // Never follow an unavailable registration into a replacement directory.
    status.requests.clear();
    if(tree.value("unavailable",false)) {
        card.add(BRANCH_PICK,L"分支",wide(tree.value("reservedBranch","")),ink);
        card.add(FETCH_NOTICE,L"状态",tree.contains("missingTree")?
            L"目录不可用，原路径已缺失。按 F5 刷新。":L"目录不可用，请检查路径并按 F5 刷新。",card.warning());
    } else {
        auto branch=treeCopy(tree,TREE_COPY_BRANCH),sha=treeCopy(tree,TREE_COPY_HEAD);
        card.add(BRANCH_PICK,L"分支",branch.empty()?L"分离 HEAD":branch,ink);
        card.add(LOG_COPY,L"提交",sha.empty()?L"尚无提交":sha,ink);
        const auto& summary=status.values.at(index);
        if(summary.is_null()) {
            if((keys || preferences.repositoryIndicators) && status.pending!=index) {
                status.requests.push_back(index);
                status.wake(h);
            }
            bool reading=status.ticking && (status.pending==index || status.queued(index));
            card.add(RELOAD,L"变更",reading?L"正在读取本地状态…":L"按 F1 检查此工作树的变更",muted);
        } else if(summary.value("ok",false))card.changes(summary);
        else if(summary.value("skipped",false))card.add(RELOAD,L"变更",L"只检查本机固定磁盘上的工作树",muted);
        else card.add(FETCH_NOTICE,L"状态",L"无法核对工作树，请按 F5 刷新列表。",card.warning());
    }
    card.present(h,row,rect,keys);
}
