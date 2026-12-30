// One state drives the native enabled flag, visible caption and explanation.
// Disabled Win32 buttons send mouse input to the parent, so both the workspace
// and the button feed the same hover tracker. The hint never takes focus.
struct CommitButton {
    enum State { Ready,Inactive,Summary,Files,Filtered,Unselectable,Empty,Unchanged,
                 External,Reading,Working,Writing,Amending,Merging };
    State state=Inactive;
    std::wstring normal,branch,wrapped;
    ULONGLONG until=0;
    HWND tracking=nullptr;
    bool mouse=false;
    static const wchar_t* progress(State s) {
        switch(s) {
        case Writing:return L"正在提交…";
        case Amending:return L"正在修改最近提交…";
        case Merging:return L"正在创建合并提交…";
        default:return nullptr;
        }
    }
    std::pair<std::wstring,std::wstring> message() const {
        switch(state) {
        case Summary:return {L"请填写提交摘要",L"按 Ctrl+G 前往摘要框，输入本次更改的简短说明。"};
        case Files:return {L"请勾选要提交的文件",L"点击文件旁的复选框，或选中文件后按空格键。"};
        case Filtered:return {L"筛选结果中没有可勾选的文件",L"清除筛选条件，再选择要提交的更改。"};
        case Unselectable:return {L"当前没有可勾选的文件",L"先处理文件列表中需要单独暂存或解决的更改。"};
        case Empty:return {L"没有可提交的更改",L"保存工作区修改后按 F5 刷新，或在提交选项中允许空提交。"};
        case Unchanged:return {L"最近提交尚未修改",L"编辑提交信息或勾选文件，再确认修改。"};
        case External:return {L"请在原工具中继续",L"当前 Git 操作需要在发起它的工具中完成。"};
        case Reading:return {L"正在加载差异",L"请在预览加载完成后重新核对并提交。"};
        case Working:return {L"正在处理仓库",L"请等当前操作结束后再试。"};
        case Writing:case Amending:case Merging:return {progress(state),L"完成后会自动刷新工作区。"};
        case Ready:return {L"Ctrl+Enter",normal};
        default:return {};
        }
    }
    void close(HWND h) {
        tracking=nullptr;
        if(std::exchange(until,0ULL))ShowWindow(GetDlgItem(h,COMMIT_HELP),SW_HIDE);
    }
    void update(HWND h,State next) {
        auto caption=progress(next)?std::wstring(progress(next)):normal;
        if(next!=state || text(h,LOCAL_COMMIT)!=caption) {
            close(h);state=next;
            set(h,LOCAL_COMMIT,caption);
            InvalidateRect(GetDlgItem(h,LOCAL_COMMIT),nullptr,FALSE);
        }
        enabled(h,LOCAL_COMMIT,state==Ready);
    }
    void title(HWND h,std::wstring value,std::wstring target={}) {
        normal=std::move(value);branch=std::move(target);
        update(h,state);
    }
    bool overflow(HWND h) const {
        auto button=GetDlgItem(h,LOCAL_COMMIT);
        RECT box{};GetClientRect(button,&box);
        auto dc=GetDC(button);
        int width=labelWidth(dc,normal.substr(0,normal.size()-branch.size()),uiFonts(h).compactFont)+
                  labelWidth(dc,branch,uiFonts(h).compactBold);
        ReleaseDC(button,dc);
        return width>box.right-px(h,16);
    }
    static std::wstring wrap(HDC dc,std::wstring_view value,int width) {
        std::wstring lines;
        while(!value.empty()) {
            int fit=0;SIZE size{};
            if(!GetTextExtentExPointW(dc,value.data(),int(value.size()),width,&fit,nullptr,&size) ||
               size_t(fit)>=value.size() || fit<2){lines+=value;break;}
            if(IS_HIGH_SURROGATE(value[fit-1]))--fit;
            auto slash=value.substr(0,fit).find_last_of(L"/-");
            if(slash!=value.npos && slash>=size_t(fit/2))fit=int(slash+1);
            lines+=value.substr(0,fit);lines+=L"\r\n";value.remove_prefix(fit);
        }
        return lines;
    }
    void show(HWND h,bool pointer) {
        auto button=GetDlgItem(h,LOCAL_COMMIT);
        if(!localMode || localLog || !IsWindowVisible(button) || state==Inactive ||
           (pointer && state==Ready && !overflow(h)))return;
        auto [heading,detail]=message();
        auto hint=GetDlgItem(h,COMMIT_HELP);
        auto u=[&](int n){return px(h,n);};
        RECT anchor{},bounds{};GetWindowRect(button,&anchor);GetClientRect(h,&bounds);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&anchor),2);
        int x=anchor.right+u(16),width=std::min(u(310),int(bounds.right)-x-u(8));
        if(width<u(160))return;
        RECT lines{0,0,width-u(26),0};
        auto dc=GetDC(h);
        auto old=SelectObject(dc,uiFonts(h).smallFont);
        wrapped=state==Ready?wrap(dc,detail,lines.right):detail;
        DrawTextW(dc,wrapped.c_str(),-1,&lines,DT_CALCRECT|DT_WORDBREAK|DT_EDITCONTROL|DT_NOPREFIX);
        SelectObject(dc,old);ReleaseDC(h,dc);
        int height=u(43)+std::clamp(int(lines.bottom),u(18),std::max(u(18),int(anchor.bottom)-contentTop(h)-u(46)));
        set(h,COMMIT_HELP,heading+L"\r\n"+detail);
        mouse=pointer;until=GetTickCount64()+6500;
        SetWindowPos(hint,HWND_TOP,x,anchor.bottom-height,width,height,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        InvalidateRect(hint,nullptr,TRUE);
    }
    void drawHelp(HWND h,const DRAWITEMSTRUCT& d) const {
        auto heading=message().first;
        auto u=[&](int n){return px(h,n);};
        auto dc=d.hDC;auto r=d.rcItem;
        fill(dc,r,border());InflateRect(&r,-1,-1);fill(dc,r,surface);
        fill(dc,{0,0,u(3),r.bottom+1},blue);
        label(dc,{u(13),u(7),r.right-u(12),u(28)},heading,uiFonts(h).compactBold,ink);
        RECT body{u(13),u(32),r.right-u(12),r.bottom-u(7)};
        auto old=SelectObject(dc,uiFonts(h).smallFont);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,muted);
        DrawTextW(dc,wrapped.c_str(),-1,&body,DT_WORDBREAK|DT_EDITCONTROL|DT_NOPREFIX|DT_END_ELLIPSIS);
        SelectObject(dc,old);
    }
    void hover(HWND h,HWND source,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_MOUSELEAVE) {
            if(tracking==source){tracking=nullptr;if(mouse)close(h);}
            return;
        }
        if(msg!=WM_MOUSEMOVE && msg!=WM_MOUSEHOVER)return;
        auto button=GetDlgItem(h,LOCAL_COMMIT);
        if(!localMode || localLog || !IsWindowVisible(button))return;
        POINT point{short(LOWORD(l)),short(HIWORD(l))};
        if(source!=button)MapWindowPoints(source,button,&point,1);
        RECT box{};GetClientRect(button,&box);
        if(!PtInRect(&box,point) || (w&(MK_LBUTTON|MK_RBUTTON)) || GetCapture()) {
            if(tracking==source){tracking=nullptr;if(mouse)close(h);}
            return;
        }
        if(tracking!=source) {
            TRACKMOUSEEVENT request{sizeof request,TME_HOVER|TME_LEAVE,source,450};
            tracking=source;TrackMouseEvent(&request);
        } else if(msg==WM_MOUSEHOVER && !until)show(h,true);
    }
    void tick(HWND h) {
        if(until && (GetTickCount64()>=until || !IsWindowVisible(GetDlgItem(h,LOCAL_COMMIT))))close(h);
        if(progress(state))InvalidateRect(GetDlgItem(h,LOCAL_COMMIT),nullptr,FALSE);
    }
    bool input(HWND h,HWND item,int id,UINT msg,WPARAM w,LPARAM l) {
        if(id==LOCAL_COMMIT) {
            hover(h,item,msg,w,l);
            if(msg==WM_WINDOWPOSCHANGED || msg==WM_SHOWWINDOW || msg==WM_ENABLE)close(h);
        }
        if(until && (msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_KILLFOCUS))close(h);
        if(msg!=WM_KEYDOWN && msg!=WM_GETDLGCODE)return false;
        if(until && w==VK_ESCAPE){if(msg==WM_KEYDOWN)close(h);return true;}
        if(w==VK_F1 && (id==LOCAL_COMMIT || id==LOCAL_SUMMARY || id==LOCAL_BODY) && localMode && !localLog) {
            if(msg==WM_KEYDOWN)show(h,false);
            return true;
        }
        if(until && msg==WM_KEYDOWN)close(h);
        return false;
    }
} commitButton;

void paintCommitCaption(HWND h,HDC dc,RECT box,COLORREF color) {
    auto u=[&](int n){return px(h,n);};
    auto& fonts=uiFonts(h);
    auto& target=commitButton.branch;
    auto title=text(h,LOCAL_COMMIT);
    if(CommitButton::progress(commitButton.state)) {
        int width=labelWidth(dc,title,fonts.compactFont);
        int x=std::max(u(6),(int(box.right)-width-u(20))/2);
        int size=u(13),y=(box.bottom-size)/2;
        {
            Gdiplus::Graphics graphics(dc);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::Pen pen(rgb(accent),float(u(2)));
            graphics.DrawArc(&pen,x,y,size,size,float(GetTickCount64()%1000)*0.36f,260.f);
        }
        box.left=x+u(20);
        label(dc,box,title,fonts.compactFont,ink);return;
    }
    InflateRect(&box,-u(8),0);
    if(target.empty() || !title.ends_with(target)){label(dc,box,title,fonts.compactFont,color,DT_CENTER);return;}
    auto action=title.substr(0,title.size()-target.size());
    int lead=labelWidth(dc,action,fonts.compactFont);
    int space=box.right-box.left;
    int width=labelWidth(dc,target,fonts.compactBold);
    if(lead+u(48)>space){action=L"提交到 ";lead=labelWidth(dc,action,fonts.compactFont);}
    int x=box.left+std::max(0,(space-lead-width)/2);
    label(dc,{x,0,x+lead,box.bottom},action,fonts.compactFont,color);
    box.left=x+lead;
    label(dc,box,target,fonts.compactBold,color);
}
