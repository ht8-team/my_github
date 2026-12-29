// The dialog is restricted to a display-only plan. Signed transfer URLs and
// service headers stay inside the core for the duration of the push.
INT_PTR CALLBACK lfsUploadProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto job=reinterpret_cast<GitJob*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_MEASUREITEM && w==LFS_FILES) {
        reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,43);return TRUE;
    }
    if(msg==WM_INITDIALOG) {
        job=reinterpret_cast<GitJob*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
    }
    if(!job)return FALSE;
    auto& plan=job->uploadPlan;
    auto& files=plan.at("files");
    auto select=[&] {
        size_t i=size_t(send(h,LFS_FILES,LB_GETCURSEL));
        if(i>=files.size())return;
        auto& row=files.at(i);
        set(h,LFS_PATH,wide(row.value("path","")));
        set(h,LFS_HASH,wide(row.value("sha256","")));
        send(h,LFS_HASH,EM_SETSEL,0,0);
        set(h,LFS_COPY,L"复制 SHA-256");
    };
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,LFS_HASH,WM_SETFONT,(WPARAM)mono,TRUE);
        set(h,HEADING,L"上传 "+displayCount(files.size())+L" 个 Git LFS 原件    ·    "+lfsByteSize(plan.value("bytes",0ULL)));
        set(h,ROUTE_TITLE,wide(job->query.value("repo",""))+L"    ·    "+job->route());
        auto ref=plan.value("ref","");
        auto tag=ref.starts_with("refs/tags/");
        set(h,INFO,(tag?L"标签    ":L"分支    ")+wide(ref.substr(tag?10:11))+L"    ·    "+
            wide(plan.value("tip","").substr(0,12)));
        set(h,LFS_HELP,plan.value("created",false)?
            L"远端仓库已创建。取消会保留空仓库及 origin。列表可能包含历史版本，上传会占用 LFS 配额。":
            L"仅列出远端缺少的原件，可能包含历史中已删除的文件。\r\n上传会占用 LFS 配额。推送失败时，已上传的原件仍会保留。");
        for(auto& row:files) {
            auto value=wide(row.value("path",""))+L"    "+lfsByteSize(row.value("bytes",0ULL))+L"    "+
                wide(row.value("commit","").substr(0,12));
            if(send(h,LFS_FILES,LB_ADDSTRING,0,(LPARAM)value.c_str())<0){EndDialog(h,IDCANCEL);return TRUE;}
        }
        send(h,LFS_FILES,LB_SETCURSEL,0);select();
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(msg==WM_DRAWITEM) {
        if(w!=LFS_FILES)return repositoryDivider(w,l);
        auto& d=*reinterpret_cast<const DRAWITEMSTRUCT*>(l);
        if(d.itemID>=files.size())return TRUE;
        auto& row=files.at(d.itemID);
        auto dc=d.hDC;auto r=d.rcItem;auto u=[&](int n){return px(h,n);};
        bool active=d.itemState&ODS_SELECTED;
        fill(dc,r,active?highlight:surface);
        auto size=lfsByteSize(row.value("bytes",0ULL));
        int right=r.right-u(10),edge=right-labelWidth(dc,size,compactBold);
        pathLabel(dc,{u(10),r.top+u(1),edge-u(10),r.top+u(22)},wide(row.value("path","")),ink,muted,compactBold);
        label(dc,{edge,r.top,right,r.bottom},size,compactBold,ink,DT_RIGHT);
        auto note=L"提交  "+wide(row.value("commit","").substr(0,12))+L"    ·    SHA-256  "+
            wide(row.value("sha256","").substr(0,16));
        label(dc,{u(10),r.top+u(20),edge-u(4),r.bottom-u(2)},note,smallFont,muted);
        if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
        return TRUE;
    }
    if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg==WM_COMMAND)switch(LOWORD(w)) {
        case LFS_FILES:if(HIWORD(w)==LBN_SELCHANGE)select();return TRUE;
        case LFS_COPY:
            set(h,LFS_COPY,Reader::copyUnicode(h,text(h,LFS_HASH))?L"已复制":L"重试复制");return TRUE;
        case IDOK:case IDCANCEL:EndDialog(h,LOWORD(w));return TRUE;
    }
    return FALSE;
}
