struct LfsCheckout {
    const Json& files;
    size_t skipped;
    std::string repo;
    std::wstring route;
    Json selected=Json::array(),downloads=Json::array();
    bool online(const Json& row) const {return !repo.empty() && row.value("download",false);}
    std::wstring note(const Json& row) const {
        if(online(row))return row.value("absent",false)?L"从 GitHub 下载并恢复缺失文件":L"从 GitHub 下载";
        if(row.at("issue")!="")return wide(row.value("issue",""));
        return row.value("absent",false)?L"工作区缺失":L"本机缓存";
    }

    void update(HWND h,bool apply=false) {
        size_t count=0,deleted=0;
        uint64_t total=0,network=0;
        std::set<std::string> objects;
        bool available=false;
        if(apply){selected=Json::array();downloads=Json::array();}
        for(size_t i=0;i<files.size();++i) {
            const auto& row=files.at(i);
            bool missing=row.at("absent").get<bool>(),ok=row.at("issue")=="";
            available|=ok && !missing;
            if(send(h,LFS_FILES,LB_GETSEL,i)!=1)continue;
            if(!ok && !online(row)) {send(h,LFS_FILES,LB_SETSEL,FALSE,i);continue;}
            ++count;
            if(missing)++deleted;
            total+=row.at("bytes").get<uint64_t>();
            if(online(row) && objects.insert(row.value("sha256","")).second)network+=row.at("bytes").get<uint64_t>();
            if(apply) {
                if(online(row))downloads.push_back(row);
                selected.push_back(row);
                selected.back()["issue"]="";
                selected.back().erase("download");
            }
        }
        auto info=count?L"已选 "+displayCount(count)+L" 个文件    ·    "+lfsByteSize(total):L"请选择要检出的文件";
        if(deleted)info+=L"    ·    将恢复 "+displayCount(deleted)+L" 个缺失文件";
        if(network)info+=L"    ·    下载 "+lfsByteSize(network);
        set(h,LFS_SIZE,info);
        set(h,IDOK,network?L"下载并检出":L"检出原件");
        set(h,LFS_HELP,network?L"GitHub  ·  "+wide(repo)+L"\n"+route:
            L"检出前校验 SHA-256。全选仅包含已缓存的指针，下载项和缺失文件需单独勾选。");
        enabled(h,LFS_SELECT,available);
        enabled(h,LFS_CLEAR,count!=0);enabled(h,IDOK,count!=0);
    }
    static INT_PTR CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<LfsCheckout*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_MEASUREITEM && w==LFS_FILES) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,42);return TRUE;
        }
        if(msg==WM_INITDIALOG) {
            SetWindowLongPtrW(h,DWLP_USER,l);self=reinterpret_cast<LfsCheckout*>(l);
            styleDialog(h);send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            size_t available=0,remote=0;
            for(const auto& row:self->files) {
                bool ok=row.at("issue")=="";
                if(ok)++available;
                if(self->online(row))++remote;
                auto line=wide(row.value("path",""))+L"  "+lfsByteSize(row.value("bytes",0ULL))+L"  "+
                    self->note(row);
                if(send(h,LFS_FILES,LB_ADDSTRING,0,(LPARAM)line.c_str())<0) {
                    EndDialog(h,IDCANCEL);return TRUE;
                }
            }
            if(remote)set(h,HEADING,L"检出 Git LFS 原件");
            set(h,INFO,L"本机 "+displayCount(available)+L" 项    ·    可下载 "+displayCount(remote)+
                L" 项    ·    不可用 "+displayCount(self->files.size()-available-remote)+
                L" 项    ·    已跳过原件或修改 "+displayCount(self->skipped)+L" 项");
            self->update(h);SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=LFS_FILES)return repositoryDivider(w,l);
            auto& d=*reinterpret_cast<const DRAWITEMSTRUCT*>(l);
            if(d.itemID>=self->files.size())return TRUE;
            auto& row=self->files.at(d.itemID);
            auto r=d.rcItem;auto dc=d.hDC;auto u=[&](int n){return px(h,n);};
            bool ok=row.at("issue")=="" || self->online(row),active=ok && (d.itemState&ODS_SELECTED);
            fill(dc,r,active?highlight:surface);
            if(ok)tickBox(h,dc,u(10),(r.top+r.bottom)/2,active,false,active);
            auto size=lfsByteSize(row.value("bytes",0ULL));
            int end=r.right-u(10),edge=end-labelWidth(dc,size,compactBold);
            pathLabel(dc,{u(33),r.top+u(1),edge-u(10),r.top+u(22)},wide(row.value("path","")),ok?ink:muted,muted,compactBold);
            label(dc,{edge,r.top,end,r.bottom},size,compactBold,ok?ink:muted,DT_RIGHT);
            auto note=self->note(row);
            note+=L"    ·    SHA-256  "+wide(row.value("sha256","").substr(0,16));
            label(dc,{u(33),r.top+u(20),edge-u(4),r.bottom-u(1)},note,smallFont,
                self->online(row)?accent:ok?muted:(dark?RGB(255,139,134):RGB(180,29,47)));
            if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
            return TRUE;
        }
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg==WM_COMMAND)switch(LOWORD(w)) {
            case LFS_FILES:
                if(HIWORD(w)==LBN_SELCHANGE)self->update(h);
                return TRUE;
            case LFS_SELECT:case LFS_CLEAR:
                for(size_t i=0;i<self->files.size();++i) {
                    const auto& row=self->files.at(i);
                    send(h,LFS_FILES,LB_SETSEL,LOWORD(w)==LFS_SELECT && !row.value("absent",false) && row.at("issue")=="",i);
                }
                self->update(h);return TRUE;
            case IDOK:
                self->update(h,true);
                if(!self->selected.empty())EndDialog(h,IDOK);
                return TRUE;
            case IDCANCEL:EndDialog(h,IDCANCEL);return TRUE;
        }
        return FALSE;
    }
};

// A successful ref update remains successful even when a cache object is
// unavailable. Keep the original operation's status and add the LFS outcome.
void appendLfsStatus(std::wstring& status,const Json& result) {
    if(!result.is_object())return;
    auto add=[&](std::wstring message) {
        if(!status.empty())status+=L"    ·    ";
        status+=message;
    };
    if(auto n=result.value("lfsRestored",0))add(L"已从缓存检出 "+displayCount(n)+L" 个 LFS 原件");
    if(auto n=result.value("lfsPending",0))add(displayCount(n)+L" 个 LFS 原件待检出，可在「仓库」菜单核对");
    if(auto n=result.value("lfsSkipped",0))add(L"按设置保留 "+displayCount(n)+L" 个 LFS 指针");
    if(result.value("lfsIncomplete",false))add(L"未完成 LFS 检查，请在「仓库」菜单核对");
}
