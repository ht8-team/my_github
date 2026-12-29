// Called only by the current branch checks popover. This dialog chooses the
// scope, and never performs network I/O or changes the active account.
struct CheckConfirmation {
    Json plan;
    std::wstring identity;
    bool failures;
};
INT_PTR CALLBACK confirmCheckProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto review=reinterpret_cast<CheckConfirmation*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        SetWindowLongPtrW(h,DWLP_USER,l);
        review=reinterpret_cast<CheckConfirmation*>(l);
        auto& plan=review->plan;
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{PULL_META,PULL_ROUTE,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,HEADING,wide(plan.value("name","")));
        set(h,PULL_META,review->identity+L"   ·   "+wide(plan.value("sha","").substr(0,10))+L"   ·   "+
            wide(plan.value("repo",""))+L"  #"+wide(plan.value("number","")));
        set(h,PULL_ROUTE,L"工作流运行 "+wide(plan.value("run",""))+L"    ·    任务 "+wide(plan.value("job","")));
        CheckRadioButton(h,CI_JOB,CI_WORKFLOW,CI_JOB);
        enabled(h,CI_FAILED,review->failures);
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg==WM_COMMAND && LOWORD(w)==IDOK && review) {
        if(IsDlgButtonChecked(h,CI_JOB)==BST_CHECKED)review->plan["scope"]="job";
        else if(IsDlgButtonChecked(h,CI_FAILED)==BST_CHECKED && review->failures)review->plan["scope"]="failed";
        else if(IsDlgButtonChecked(h,CI_WORKFLOW)==BST_CHECKED)review->plan["scope"]="workflow";
        else return TRUE;
        EndDialog(h,IDOK);return TRUE;
    }
    return FALSE;
}
