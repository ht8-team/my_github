void pickLocal(HWND h,int id,std::string ref={});
bool branchAction(int id) {
    return id==BRANCH_FROM || id==BRANCH_COMPARE_LOCAL || id==BRANCH_COPY_TIP || id==BRANCH_COPY_NAME || id==BRANCH_RENAME || id==BRANCH_DELETE || id==BRANCH_WEB ||
        id==BRANCH_COPY_WEB || id==BRANCH_COMPARE_WEB || id==BRANCH_COPY_COMPARE || id==BRANCH_PULLS || id==BRANCH_PULL_WEB || id==BRANCH_PULL_COPY;
}
// A local name may start with "origin/". Only the source group determines
// whether the selected row is a local branch or a remote-tracking ref.
struct BranchTarget {
    std::string name;
    bool tracking=false;
    std::string folder=desktop.path,owner=recentOwner();
    Json version=desktop.version;
    std::optional<std::string> expectedTip;
    bool current() const {return !tracking && name==version.value("branch","");}
    std::string tip() const {
        return (tracking?desktop.trackingTips:desktop.branchTips).value(name,"");
    }
    bool occupied() const {
        if(tracking)return false;
        for(const auto& tree:localView.worktrees) {
            if(tree.value("current",false))continue;
            auto reserved=tree.contains("identity")?tree.at("identity").value("branch",""):tree.value("reservedBranch","");
            if(reserved==name)return true;
        }
        return false;
    }
    bool editable() const {
        return !tracking && !localView.detached && !localView.merging() && localView.amendSha.empty() &&
            desktop.branchTips.contains(name) && !occupied();
    }
    bool removable() const {
        return editable() && !current() && name!="main" && name!="master" && name!=desktop.defaultBranch;
    }
    bool hasDraft() const {
        auto it=desktop.messages.find({desktop.draftKey.first,name});
        return it!=desktop.messages.end() && !it->second.empty();
    }
    std::string upstream() const {
        auto repo=desktop.origin.value("repo","");
        if(repo.empty() || (tracking && !name.starts_with("origin/")))return {};
        try {if(mygh::githubRepository(repo)!=repo)return {};}
        catch(const std::runtime_error&) {return {};}
        auto target=tracking?name.substr(7):desktop.originBranches.value(name,"");
        if(!mygh::validBranchName(target) || !desktop.trackingTips.contains("origin/"+target))return {};
        return target;
    }
    std::string web(bool compare=false) const {
        auto ref=upstream();
        return ref.empty()?"":"https://github.com/"+desktop.origin.value("repo","")+(compare?"/compare/":"/tree/")+mygh::encode(ref);
    }
    std::string pullUrl() const {
        auto badge=branchPulls.find(upstream());
        return badge && badge->count==1?"https://github.com/"+desktop.contributionRepo()+"/pull/"+badge->number:"";
    }
    bool allows(int id) const {
        if(id==BRANCH_PULLS)return (selected<0 || !accounts.at(selected).contains("sshRepo")) && !upstream().empty();
        if(id==BRANCH_PULL_WEB || id==BRANCH_PULL_COPY)return !pullUrl().empty();
        if(id==BRANCH_COMPARE_LOCAL)return !current() && localView.canCompare && !localView.merging() &&
            localView.amendSha.empty() && !version.value("head","").empty() && !tip().empty();
        if(id==BRANCH_FROM)return canNewBranch() && !initialBranch() && !localView.detached && !tip().empty();
        if(id==BRANCH_COPY_TIP)return !tip().empty();
        if(id==BRANCH_COPY_NAME)return !name.empty();
        if(id==BRANCH_RENAME)return editable();
        if(id==BRANCH_DELETE)return removable();
        if(id==BRANCH_WEB || id==BRANCH_COPY_WEB || id==BRANCH_COMPARE_WEB || id==BRANCH_COPY_COMPARE)return !web().empty();
        return false;
    }
    HMENU menu(bool toolbar,bool unavailable=false) const {
        auto out=CreatePopupMenu();
        auto add=[&](int id,const wchar_t* text,bool enabled) {
            AppendMenuW(out,MF_STRING|(enabled?MF_ENABLED:MF_GRAYED),id,text);
        };
        bool bound=occupied();
        if(!toolbar)add(IDOK,!bound?L"切换到此分支":unavailable?L"检查工作树记录…":L"切换到已有工作树",!current());
        if(!toolbar)add(BRANCH_COMPARE_LOCAL,L"与当前分支比较\tCtrl+Shift+B",allows(BRANCH_COMPARE_LOCAL));
        add(BRANCH_FROM,toolbar?L"从当前分支新建…":L"从此分支新建…\tCtrl+Shift+N",allows(BRANCH_FROM));
        add(BRANCH_RENAME,toolbar?L"重命名…":L"重命名…\tF2",editable());
        add(BRANCH_COPY_NAME,toolbar?L"复制分支名":L"复制分支名\tCtrl+C",true);
        add(BRANCH_COPY_TIP,L"复制最新提交 ID",allows(BRANCH_COPY_TIP));
        if(!web().empty()) {
            add(BRANCH_WEB,L"在 GitHub 上查看分支",true);
            add(BRANCH_COPY_WEB,L"复制 GitHub 分支链接",true);
            add(BRANCH_COMPARE_WEB,toolbar?L"在 GitHub 上比较分支\tCtrl+Shift+C":L"在 GitHub 上比较分支",true);
            add(BRANCH_COPY_COMPARE,L"复制 GitHub 比较链接",true);
            if(allows(BRANCH_PULLS)) {
                auto badge=branchPulls.find(upstream());
                if(badge && badge->count==1) {
                    add(BRANCH_PULL_WEB,(L"在 GitHub 查看拉取请求 "+badge->caption()).c_str(),true);
                    add(BRANCH_PULL_COPY,L"复制拉取请求链接",true);
                }
                add(BRANCH_PULLS,L"查看此分支的拉取请求…",true);
            }
        }
        if(!toolbar)add(TREE_NEW,L"在新工作树中检出…",canAddWorktree() && !bound && !current());
        AppendMenuW(out,MF_SEPARATOR,0,nullptr);
        add(BRANCH_DELETE,toolbar?L"删除本地分支…":L"删除本地分支…\tDel",removable());
        return out;
    }
    bool matches() const {
        return localMode && folder==desktop.path && version==desktop.version && owner==recentOwner() &&
            !desktop.busy() && (!expectedTip || *expectedTip==tip());
    }
    void run(HWND h,int id) const {
        if(!matches()){set(h,STATUS,L"分支已变化，请刷新仓库后重试");return;}
        if(!allows(id))return;
        if(id==BRANCH_FROM) {
            if(desktop.canLeaveAmend(h))chooseBranchStart(h,{},name,tracking);
            return;
        }
        if(id==BRANCH_COMPARE_LOCAL){desktop.compareHistory(h,name,true,tracking,tip());return;}
        if(id==BRANCH_COPY_TIP) {
            set(h,STATUS,Reader::copyUnicode(h,wide(tip()))?L"已复制最新提交 ID":L"无法写入剪贴板，请重试");return;
        }
        if(id==BRANCH_PULLS){pickLocal(h,BRANCH_PICK,upstream());return;}
        if(id==BRANCH_COPY_COMPARE) {
            set(h,STATUS,Reader::copyUnicode(h,wide(web(true)))?L"已复制 GitHub 比较链接":L"无法写入剪贴板，请重试");
            return;
        }
        if(id==BRANCH_PULL_COPY) {
            set(h,STATUS,Reader::copyUnicode(h,wide(pullUrl()))?L"已复制拉取请求链接":L"无法写入剪贴板，请重试");
            return;
        }
        if(id==BRANCH_COPY_NAME || id==BRANCH_COPY_WEB) {
            auto value=id==BRANCH_COPY_NAME?wide(name):wide(web());
            set(h,STATUS,Reader::copyUnicode(h,value)?(id==BRANCH_COPY_NAME?L"已复制分支名  "+value:L"已复制 GitHub 分支链接"):
                L"无法写入剪贴板，请重试");
            return;
        }
        if(id==BRANCH_WEB || id==BRANCH_COMPARE_WEB || id==BRANCH_PULL_WEB) {
            if(!browser(h,id==BRANCH_PULL_WEB?pullUrl():web(id==BRANCH_COMPARE_WEB)))set(h,STATUS,L"无法打开默认浏览器，请从分支菜单复制链接");
            return;
        }
        if(desktop.task.valid()){set(h,STATUS,L"请等待仓库刷新后再试");return;}
        auto sourceTip=tip();
        if(id==BRANCH_RENAME) {
            if(current() && !localView.stashes.empty()){set(h,STATUS,L"请先处理当前分支的搁置记录");return;}
            BranchForm form{true,name};
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(BRANCH_DIALOG),h,branchProc,(LPARAM)&form)!=IDOK)return;
            if(!matches() || desktop.task.valid() || !editable()){set(h,STATUS,L"请刷新后重新选择分支");return;}
            desktop.start(h,{{"op","renameBranch"},{"version",version},{"source",name},{"sourceHead",sourceTip},
                {"target",form.name},{"confirmed",true}});
        } else if(id==BRANCH_DELETE) {
            if(hasDraft()){set(h,STATUS,L"该分支有提交草稿，请先切回该分支处理");return;}
            desktop.start(h,{{"op","deleteBranchPreview"},{"version",version},{"target",name},{"targetHead",sourceTip}});
        }
    }
};
void showCurrentBranchMenu(HWND h,LPARAM location) {
    if(desktop.busy() || !desktop.version.is_object() || localView.detached || initialBranch())return;
    BranchTarget target{desktop.version.value("branch","")};
    if(!desktop.branchTips.contains(target.name))return;
    POINT point{short(LOWORD(location)),short(HIWORD(location))};
    if(location==-1) {
        RECT r{};GetWindowRect(GetDlgItem(h,BRANCH_PICK),&r);
        point={r.left,r.bottom};
    }
    auto menu=target.menu(true);
    int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,h,nullptr);
    DestroyMenu(menu);
    if(id)target.run(h,id);
}
INT_PTR CALLBACK branchDeleteProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        const auto& plan=*reinterpret_cast<const Json*>(l);
        styleDialog(h);
        auto count=plan.value("unique",size_t{});
        auto branch=wide(plan.at("version").value("branch",""));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,BRANCH_IMPACT,WM_SETFONT,(WPARAM)compactBold,TRUE);
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,HEADING,count?L"此分支尚未合入":L"删除本地分支？");
        set(h,ROUTE_TITLE,wide(plan.value("target",""))+L"    ·    "+wide(plan.value("targetHead","").substr(0,8)));
        set(h,BRANCH_IMPACT,count?L"还有 "+displayCount(count)+L" 个提交未合入 "+branch:L"全部提交已合入 "+branch);
        set(h,INFO,count?L"请先将分支合入当前分支，再尝试删除。工作区和远程分支不会改变。":
            L"仅删除本地分支及其跟踪设置。远程分支和当前工作区保持不变。\r\n此操作无法在应用中撤销。");
        enabled(h,IDOK,!count);
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(msg==WM_DRAWITEM) {
        if(w!=REPO_BADGE)return repositoryDivider(w,l);
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        fill(item.hDC,item.rcItem,surface);
        glyph(item.hDC,BRANCH_PICK,0,0,px(h,18),accent);
        return TRUE;
    }
    if(msg==WM_COMMAND && (LOWORD(w)==IDOK || LOWORD(w)==IDCANCEL)) {
        if(LOWORD(w)==IDCANCEL || IsWindowEnabled(GetDlgItem(h,IDOK)))EndDialog(h,LOWORD(w));
        return TRUE;
    }
    return FALSE;
}
bool reviewBranchDelete(HWND h,const Json& plan) {
    BranchTarget target{plan.value("target","")};
    if(target.version!=plan.at("version") || !target.removable() || target.hasDraft())return false;
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(BRANCH_DELETE_DIALOG),h,branchDeleteProc,(LPARAM)&plan)!=IDOK)return false;
    return !plan.value("unique",size_t{}) && target.matches() && target.removable() &&
        !desktop.task.valid() && !target.hasDraft();
}
