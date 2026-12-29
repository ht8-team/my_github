// Exercise the nested modal window, including the real list box and clipboard.
struct QueueDriver {
    bool external,paged;
    int stage=0;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<QueueDriver*>(GetPropW(owner,L"QueueDriver"));
        if(!self || self->stage==3)return;
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        auto require=[&](bool ok,int line) {
            if(ok)return;
            std::cerr<<"Rebase queue failed at "<<line<<" stage "<<self->stage
                     <<" "<<toUtf8(text(dlg,INFO))<<std::endl;
            std::exit(408);
        };
        require(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg) || !GetDlgItem(dlg,QUEUE_STEPS))return;
        int count=int(send(dlg,QUEUE_STEPS,LB_GETCOUNT));
        require(text(dlg,QUEUE_PAGE)!=L"不可用",__LINE__);
        if(count<=0)return;
        auto row=[&](int i) {
            int len=int(send(dlg,QUEUE_STEPS,LB_GETTEXTLEN,i));
            require(len>0,__LINE__);
            std::wstring value(size_t(len)+1,L'\0');
            require(send(dlg,QUEUE_STEPS,LB_GETTEXT,i,(LPARAM)value.data())==len,__LINE__);
            value.resize(len);return value;
        };
        bool external=self->external;
        auto sha=wide(external?localView.mergeState.value("head",""):desktop.version.value("head",""));
        if(self->stage==1) {
            require(count==2 && row(0).starts_with(L"51  待处理") && !IsWindowEnabled(GetDlgItem(dlg,QUEUE_NEXT)) &&
                IsWindowEnabled(GetDlgItem(dlg,QUEUE_BACK)) && !IsWindowEnabled(GetDlgItem(dlg,IDOK)) &&
                row(0).find(L"private-text")==std::wstring::npos,__LINE__);
            self->stage=2;send(dlg,QUEUE_CURRENT,BM_CLICK);return;
        }
        require(count==(self->paged?50:external?3:2) && send(dlg,QUEUE_STEPS,LB_GETCURSEL)==1 &&
            (IsWindowVisible(GetDlgItem(dlg,QUEUE_NEXT))!=FALSE)==self->paged,__LINE__);
        auto first=row(0),current=row(1);
        require(first.find(external?L"已处理":L"已预演")!=first.npos &&
            first.find(external?L"添加偏好设置":L"新增布局选项")!=first.npos &&
            current.find(external?L"调整布局宽度":L"提高紧凑视图可读性")!=current.npos &&
            current.find(external?L"Alice":L"Bob")!=current.npos && sha.size()==40 && current.ends_with(sha),__LINE__);
        if(external)require(row(2).find(L"启用新布局")!=std::wstring::npos,__LINE__);
        if(self->paged && !self->stage) {
            self->stage=1;send(dlg,QUEUE_NEXT,BM_CLICK);return;
        }
        self->stage=3;
        if(!self->paged)require(snapshot(dlg,external?L"external-rebase-queue":L"rebase-queue"),__LINE__);
        send(dlg,QUEUE_STEPS,LB_SETCURSEL,0);
        SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(QUEUE_STEPS,LBN_SELCHANGE),(LPARAM)GetDlgItem(dlg,QUEUE_STEPS));
        require(text(dlg,INFO).ends_with(first.substr(first.size()-40)),__LINE__);
        send(dlg,QUEUE_CURRENT,BM_CLICK);
        require(send(dlg,QUEUE_STEPS,LB_GETCURSEL)==1 && text(dlg,INFO).ends_with(sha),__LINE__);
        send(dlg,IDOK,BM_CLICK);
        require(text(dlg,INFO).starts_with(L"已复制") && OpenClipboard(dlg),__LINE__);
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto ptr=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool matches=ptr && sha==ptr;
        if(ptr)GlobalUnlock(data);
        EmptyClipboard();CloseClipboard();require(matches,__LINE__);
        send(dlg,IDCANCEL,BM_CLICK);
    }
};
void inspectQueue(HWND owner,bool external,RebaseQueue* paged=nullptr) {
    QueueDriver driver{external,paged!=nullptr};
    if((!paged && !IsWindowVisible(GetDlgItem(owner,QUEUE_OPEN))) || !SetPropW(owner,L"QueueDriver",&driver) ||
       !SetTimer(owner,124,40,QueueDriver::tick))std::exit(409);
    if(paged)paged->open(owner);
    else send(owner,QUEUE_OPEN,BM_CLICK);
    KillTimer(owner,124);RemovePropW(owner,L"QueueDriver");
    if(driver.stage!=3)std::exit(410);
}
