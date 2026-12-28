// Both the comparison view and the asynchronous branch picker pass the
// original source tip through every conflict and the final confirmation.
void reviewRebase(HWND h,Json q,Json& plan) {
    auto mode=plan.value("mode","");
    if(mode=="current") {
        set(h,STATUS,L"当前分支已包含基底的所有提交，无需变基");controls(h);return;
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
    set(h,STATUS,L"变基已取消，原有提交和工作区保持不变");controls(h);
}
bool canUndoRebase() const {
    return rewriteReceipt.is_object() && rewriteReceipt.value("rebase",false) && !localView.detached &&
        localView.amendSha.empty() && rewriteReceipt.at("path")==path && rewriteReceipt.at("branch")==version.at("branch") &&
        rewriteReceipt.at("commit")==version.at("head");
}
void undoRebase(HWND h) {
    if(busy() || !canUndoRebase())return;
    if(task.valid()){deferred=UNDO_REBASE;return;}
    auto q=rewriteReceipt;
    q["version"]=version;q["op"]="undoRebase";
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(RESET_DIALOG),h,historyMoveProc,(LPARAM)&q)==IDOK) {
        q["confirmed"]=true;start(h,std::move(q));
    }
}
