// Review the same staged or worktree versions that the commit will consume.
// No repository operation runs from this window, including on the continue path.
struct LargeReview {
    std::vector<size_t> indices;
    size_t rejected=0;
    LargeReview() {
        for(size_t i=0;i<rows.size();++i) {
            auto& row=rows.at(i);
            if(!localView.chosen(row) || !row.contains("largeBytes"))continue;
            indices.push_back(i);
            if(row.value("overLimit",false))++rejected;
        }
    }
    static std::wstring sizeText(const Json& row) {
        auto bytes=row.value("largeBytes",0ULL);
        return displayDecimal(double(bytes)/1048576.)+L" MiB";
    }
    static INT_PTR CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto view=reinterpret_cast<LargeReview*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_MEASUREITEM && w==LARGE_LIST) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,39);return TRUE;
        }
        if(msg==WM_INITDIALOG) {
            styleDialog(h);SetWindowLongPtrW(h,DWLP_USER,l);
            view=reinterpret_cast<LargeReview*>(l);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            set(h,HEADING,view->rejected?displayCount(view->rejected)+L" 个文件超过 GitHub 推送上限":
                displayCount(view->indices.size())+L" 个文件超过 50 MiB");
            set(h,INFO,view->rejected?L"GitHub.com 会拒绝包含超过 100 MiB 普通文件的推送。继续后仍需确认本地提交。":
                L"GitHub.com 会对超过 50 MiB 的普通文件发出警告。提交这些文件会增加仓库体积。");
            if(!view->rejected)set(h,IDOK,L"继续");
            for(auto index:view->indices) {
                auto& row=rows.at(index);
                auto value=wide(row.value("path",""))+L"  "+sizeText(row)+(row.value("staged",false)?L"  暂存版本":L"  工作区版本");
                send(h,LARGE_LIST,LB_ADDSTRING,0,(LPARAM)value.c_str());
            }
            send(h,LARGE_LIST,LB_SETCURSEL,0);
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(!view)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=LARGE_LIST)return repositoryDivider(w,l);
            const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
            if(d.itemID>=view->indices.size())return TRUE;
            auto index=view->indices[d.itemID];
            const auto& row=rows.at(index);
            auto dc=d.hDC;auto r=d.rcItem;auto u=[&](int n){return px(h,n);};
            bool active=d.itemState&ODS_SELECTED;
            fill(dc,r,active?highlight:surface);
            auto size=sizeText(row);
            int right=r.right-u(10),edge=right-labelWidth(dc,size,compactBold);
            pathLabel(dc,{u(9),r.top+u(1),edge-u(10),r.top+u(21)},wide(row.value("path","")),ink,muted,compactBold);
            label(dc,{edge,r.top,right,r.bottom},size,compactBold,row.value("overLimit",false)?
                (dark?RGB(255,139,134):RGB(180,29,47)):ink,DT_RIGHT);
            std::wstring detail=row.value("staged",false)?L"暂存版本":L"工作区版本";
            detail+=row.value("overLimit",false)?L"    ·    无法推送":L"    ·    体积提醒";
            if(!changeList.visible(index))detail+=L"    ·    筛选外";
            label(dc,{u(9),r.top+u(19),edge-u(5),r.bottom-u(1)},detail,smallFont,muted);
            if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
            return TRUE;
        }
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg==WM_COMMAND)switch(LOWORD(w)) {
            case LARGE_HELP:
                browser(h,"https://docs.github.com/repositories/working-with-files/managing-large-files/about-git-large-file-storage");
                return TRUE;
            case IDOK:case IDCANCEL:case LARGE_EXCLUDE:
                EndDialog(h,LOWORD(w));return TRUE;
        }
        return FALSE;
    }
};

std::wstring lfsByteSize(uint64_t bytes) {
    return bytes>=1024ull*1024*1024?displayDecimal(bytes/1073741824.)+L" GiB":
            bytes>=1024*1024?displayDecimal(bytes/1048576.)+L" MiB":
            bytes>=1024?displayDecimal(bytes/1024.)+L" KiB":displayCount(bytes)+L" B";
}
#include "lfs_checkout.inc"
#include "lfs_upload.inc"

INT_PTR CALLBACK lfsConfirm(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        const auto& result=*reinterpret_cast<const Json*>(l);
        const auto& plan=result.at("plan");
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,LFS_HASH,WM_SETFONT,(WPARAM)mono,TRUE);
        set(h,LFS_PATH,wide(plan.value("path","")));
        auto bytes=plan.value("bytes",0ULL);
        auto size=lfsByteSize(bytes);
        if(bytes>=1024)size+=L"  ("+displayCount(bytes)+L" 字节)";
        set(h,LFS_SIZE,size+(result.value("cached",false)?L"    ·    复用已校验的本地对象":L"    ·    将写入本地 LFS 缓存"));
        set(h,LFS_HASH,wide(plan.value("sha256","")));
        send(h,LFS_HASH,EM_SETSEL,0,0);
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg==WM_COMMAND)switch(LOWORD(w)) {
        case LFS_COPY:
            set(h,LFS_COPY,Reader::copyUnicode(h,text(h,LFS_HASH))?L"已复制":L"重试复制");return TRUE;
        case IDOK:case IDCANCEL:EndDialog(h,LOWORD(w));return TRUE;
    }
    return FALSE;
}
