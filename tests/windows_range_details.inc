struct RangeDriver {
    bool outside,done=false,first=true;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void require(bool condition,int line) {
        if(!condition){std::cerr<<"Range details failed at "<<line<<std::endl;std::exit(429);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<RangeDriver*>(GetPropW(owner,L"RangeTest"));
        if(!self || self->done)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,RANGE_COUNT))return;
        auto& form=*reinterpret_cast<RangeDetails*>(GetWindowLongPtrW(h,DWLP_USER));
        if(form.task.valid())return;
        if(form.outside!=self->outside || !form.error.empty()) {
            std::cerr<<"Range tab requested="<<self->outside<<" actual="<<form.outside
                <<" focus="<<GetDlgCtrlID(GetFocus())<<" read error="<<!form.error.empty()<<std::endl;
            self->done=true;snapshot(h,L"range-error");require(false,__LINE__);
        }
        require(IsDlgButtonChecked(h,self->outside?RANGE_OUT:RANGE_IN)==BST_CHECKED,__LINE__);
        self->done=true; // snapshot pumps messages
        if(!self->outside && self->first) {
            require(form.loaded==100 && form.remaining()==1 && form.visible.size()==102 &&
                IsWindowVisible(GetDlgItem(h,RANGE_MORE)) && form.included[2].extra &&
                form.included[2].title==L"保存置顶顺序" && snapshot(h,L"range-members"),__LINE__);
            set(h,QUERY,L"Topic revision 1");
            send(h,RANGE_MORE,BM_CLICK);
            self->first=false;self->done=false;return;
        }
        if(self->outside) {
            require(form.visible.size()==1 && form.current(h) && !form.current(h)->extra &&
                form.current(h)->sha==wide(rows.at(2).value("sha","")) && snapshot(h,L"range-excluded"),__LINE__);
        } else {
            require(form.loaded==101 && !form.remaining() && !IsWindowVisible(GetDlgItem(h,RANGE_MORE)) &&
                form.visible.size()==12 && form.included.back().title==L"Topic revision 1",__LINE__);
            set(h,QUERY,L"ADA LEE");require(form.visible.size()==100,__LINE__);
            set(h,QUERY,L"no matching member");
            require(IsWindowVisible(GetDlgItem(h,OPT_EMPTY)) && !IsWindowEnabled(GetDlgItem(h,RANGE_COPY)),__LINE__);
            set(h,QUERY,form.included.back().sha);
            require(form.visible.size()==1 && form.current(h) && form.current(h)->extra &&
                form.current(h)->title==L"Topic revision 1",__LINE__);
        }
        auto expected=form.current(h)->sha;
        SetFocus(GetDlgItem(h,ITEMS));
        require(historyKey(h,VK_CONTROL,'C') && OpenClipboard(h),__LINE__);
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto value=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool same=value && expected==value;
        if(value)GlobalUnlock(data);
        CloseClipboard();require(same,__LINE__);
        set(h,QUERY,L"");
        int start=self->outside?RANGE_OUT:RANGE_IN;
        SetFocus(GetDlgItem(h,start));send(h,start,WM_KEYDOWN,VK_RIGHT);
        require(form.outside!=self->outside && form.visible.size()==(self->outside?1u:0u),__LINE__);
        send(h,IDCANCEL,BM_CLICK);
    }
    void run(HWND owner) {
        auto prior=localView.commits.rows;
        int before=desktop.cursor,file=desktop.fileIndex;
        int id=outside?LOG_EXCLUDED:LOG_INCLUDED;
        SetFocus(GetDlgItem(owner,ITEMS));
        require(IsWindowVisible(GetDlgItem(owner,id)) && IsWindowEnabled(GetDlgItem(owner,id)),__LINE__);
        send(owner,id,WM_MOUSEMOVE,0,MAKELPARAM(5,5));
        require(localView.summary.marked(rows.at(2),outside) &&
            localView.summary.marked(rows.at(1),true)!=outside && GetFocus()==GetDlgItem(owner,ITEMS),__LINE__);
        require(snapshot(owner,outside?L"range-hover-out":L"range-hover-in"),__LINE__);
        send(owner,id,WM_MOUSELEAVE);require(!localView.summary.highlightGroup,__LINE__);
        require(SetPropW(owner,L"RangeTest",this) && SetTimer(owner,199,45,tick),__LINE__);
        send(owner,id,BM_CLICK);
        KillTimer(owner,199);RemovePropW(owner,L"RangeTest");
        require(done && desktop.cursor==before && desktop.fileIndex==file && localView.commits.rows==prior,__LINE__);
    }
};
void rangeDetailsWindows(HWND h,const auto& settle) {
    auto require=RangeDriver::require;
    desktop.open(h,"range-desktop");require(settle() && rows.empty(),__LINE__);
    auto version=desktop.version;
    send(h,LOCAL_HISTORY,BM_CLICK);
    require(settle() && localLog && rows.size()>=3 && rows.at(1).at("title")=="加载最近访问的仓库" &&
        rows.at(2).at("title")=="保存置顶顺序",__LINE__);
    require(historyClick(h,1,MK_SHIFT) && settle() && text(h,LOG_INCLUDED)==L"计入 103" &&
        text(h,LOG_EXCLUDED)==L"未计入 0" && localView.files.size()==2,__LINE__);
    auto menu=commitMenu(1);
    bool enabledItem=GetMenuState(menu,LOG_INCLUDED,MF_BYCOMMAND)==MF_ENABLED;
    DestroyMenu(menu);require(enabledItem,__LINE__);
    RangeDriver{false}.run(h);
    require(historyClick(h,1,0) && settle() && historyClick(h,2,MK_SHIFT) && settle() &&
        text(h,LOG_INCLUDED)==L"计入 1" && text(h,LOG_EXCLUDED)==L"未计入 1",__LINE__);
    RangeDriver{true}.run(h);
    send(h,LOCAL_CHANGES,BM_CLICK);
    require(settle() && !localLog && rows.empty() && desktop.version==version &&
        !IsWindowVisible(GetDlgItem(h,LOG_INCLUDED)) && !IsWindowVisible(GetDlgItem(h,LOG_EXCLUDED)),__LINE__);
    std::cout<<"PASS merge range: 101 extra commits, two pages, excluded selection and clipboard"<<std::endl;
}
