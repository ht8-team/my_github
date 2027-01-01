Json pausedRebase,finishingRebase;
bool hasPausedRebase() const {
    return pausedRebase.is_object() && pausedRebase.at("owner")==recentOwner() &&
        pausedRebase.at("path")==path && pausedRebase.at("branch")==version.at("branch");
}
void checkPausedRebase() {
    pausedRebase=nullptr;
    if(localView.detached || path.empty() || version.value("branch","").empty())return;
    try {
        auto saved=rebaseDraft::read(rebaseDraft::scope(path,version));
        if(saved.is_null())return;
        pausedRebase={{"owner",recentOwner()},{"path",path},{"branch",version.at("branch")},
            {"target",saved.at("target")},{"revision",saved.at("revision")},{"position",saved.at("position")},
            {"total",saved.at("total")}};
    } catch(...) {} // Keep unreadable records. A new save also checks before replacing anything.
}
void draftCommand(HWND h,int command) {
    if(busy() || !hasPausedRebase() || localView.detached || localView.merging())return;
    if(task.valid()){deferred=command;return;}
    try {
        auto key=rebaseDraft::scope(path,version);
        auto saved=rebaseDraft::read(key);
        if(!saved.is_object() || saved.at("revision")!=pausedRebase.at("revision"))
            throw std::runtime_error("草稿已在其他窗口更新");
        auto revision=saved.value("revision","");
        if(command==REBASE_FORGET) {
            auto prompt=L"放弃将 "+wide(version.value("branch",""))+L" 变基到 "+wide(saved.value("target",""))+
                L" 的草稿？\n\n已保存的冲突处理结果将被删除。分支、暂存区和工作区保持不变。";
            if(MessageBoxW(h,prompt.c_str(),L"放弃变基草稿",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return;
            rebaseDraft::update(key,revision,nullptr);
            pausedRebase=nullptr;suggest(h);arrange(h);set(h,STATUS,L"已放弃变基草稿");return;
        }
        if(!localView.amendSha.empty()){set(h,STATUS,L"请先结束修改提交");return;}
        if(saved.at("version")!=version) {
            set(h,STATUS,L"分支提交或暂存区已变化。草稿已保留，可从「分支」菜单放弃。");return;
        }
        Json q={{"op","rebasePreview"},{"action","rebase"},{"version",version},{"author",author},{"email",email},
                {"target",saved.at("target")},{"targetHead",saved.at("targetHead")},{"remote",saved.at("remote")},
                {"draftRevision",revision},{"draftScope",key},{"resolutions",std::move(saved.at("resolutions"))}};
        saved.erase("resolutions");
        q["resume"]=std::move(saved);
        start(h,std::move(q));
    } catch(...) {
        checkPausedRebase();suggest(h);arrange(h);
        set(h,STATUS,L"变基草稿已变化或不可用，请检查后重试。");
    }
}
// Both the comparison view and the asynchronous branch picker pass the
// original source tip through every conflict and the final confirmation.
void reviewRebase(HWND h,Json q,Json& plan) {
    auto scope=rebaseDraft::scope(path,version);
    if((q.contains("draftScope") && q.at("draftScope")!=scope) ||
       (q.contains("resume") && !rebaseDraft::matches(q.at("resume"),plan))) {
        set(h,STATUS,L"变基冲突或账号已变化，未应用草稿。");controls(h);return;
    }
    q["draftScope"]=scope;
    auto mode=plan.value("mode","");
    if(mode=="current") {
        historyNotice.upToDate(h,plan);controls(h);return;
    }
    q["targetHead"]=plan.at("targetHead");
    if(mode=="fastForward") {
        q["mode"]=mode;q["commits"]=plan.at("commits");q["review"]=plan.at("review");
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(RESET_DIALOG),h,historyMoveProc,(LPARAM)&q)==IDOK) {
            q["op"]="rebase";q["confirmed"]=true;start(h,std::move(q));return;
        }
    } else if(reviewSeries(h,q,plan)) {
        start(h,std::move(q));return;
    }
    if(q.value("paused",false)) {
        checkPausedRebase();suggest(h);arrange(h);
        set(h,STATUS,L"已暂停变基，可从「分支 → 继续变基」恢复。工作区保持不变。");
    } else set(h,STATUS,q.contains("draftRevision")?L"已退出预览，上次保存的变基草稿仍可继续":
        L"变基已取消，原有提交和工作区保持不变");
    controls(h);
}
bool canUndoRebase() const {
    return localMode && rewriteReceipt.is_object() && rewriteReceipt.value("rebase",false) &&
        !localView.detached && !localView.merging() && !fetching.job && !cloning.job &&
        localView.amendSha.empty() && rewriteReceipt.at("path")==path && rewriteReceipt.at("branch")==version.at("branch") &&
        rewriteReceipt.at("commit")==version.at("head");
}
void undoRebase(HWND h) {
    if(busy() || !canUndoRebase())return;
    if(task.valid()){deferred=UNDO_REBASE;return;}
    auto receipt=rewriteReceipt;
    auto owner=recentOwner();
    auto reference=checkout;
    auto q=receipt;
    q["version"]=version;q["op"]="undoRebase";
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(RESET_DIALOG),h,historyMoveProc,(LPARAM)&q)==IDOK) {
        if(task.valid() || !canUndoRebase() || rewriteReceipt!=receipt || q.at("version")!=version ||
           owner!=recentOwner() || reference!=checkout) {
            set(h,STATUS,L"工作树或变基记录已变化，请刷新后重新确认。");return;
        }
        historyNotice.dismiss(h);
        q["confirmed"]=true;start(h,std::move(q));
    }
}
