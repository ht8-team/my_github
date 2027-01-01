// This dialog owns a read-only query, never the conflict editor's request or
// its uncommitted text. Moving between pages always rechecks the Git snapshot.
bool repositoryDivider(WPARAM,LPARAM);
struct RebaseQueue {
    std::string folder;
    Json query;
    int position,total;
    std::wstring branch,base;
    bool preview;
    std::future<Json> task;
    Json entries=Json::array();
    int page=0,currentPage=0,pages=1;
    bool returning=false;
    static RebaseQueue external(const std::string& root,const Json& version,const Json& step,const Json& checkout=nullptr) {
        bool pick=step.value("sequence",false);
        Json request={{"op",pick?"externalPickQueue":"externalRebaseQueue"},{"version",version},
                      {pick?"pickState":"rebaseState",step}};
        if(checkout.is_object())request["branchCheckout"]=checkout;
        return {root,std::move(request),
            step.value("position",0),step.value("total",0),wide(step.value("branch","")),
            wide(step.value(pick?"original":"onto","").substr(0,8)),false};
    }
    static RebaseQueue native(const Json& q,const Json& plan) {
        return {q.at("draftScope").value("root",""),{{"op","rebaseQueue"},{"version",q.at("version")},
            {"target",q.at("target")},{"remote",q.value("remote",false)},{"targetHead",q.at("targetHead")},
            {"conflictSha",plan.at("conflictSha")},{"position",plan.at("position")}},
            plan.value("position",0),plan.value("total",0),wide(q.at("version").value("branch","")),
            wide(q.value("target",""))+L"  "+wide(q.value("targetHead","").substr(0,8)),true};
    }
    void open(HWND owner) {
        returning=false;entries.clear();
        DialogBoxParamW(app,MAKEINTRESOURCEW(REBASE_QUEUE_DIALOG),owner,proc,(LPARAM)this);
    }
    const wchar_t* status(int n) const {
        return n<position?(preview?L"已预演":L"已处理"):n==position?L"当前步骤":L"待处理";
    }
    static std::wstring title(const Json& entry) {
        if(entry.contains("title"))return wide(entry.value("title",""));
        if(entry.value("missing",false))return L"提交不可用或缩写不唯一";
        auto action=entry.value("action","");
        if(action=="exec")return L"执行命令（参数已隐藏）";
        if(action=="break")return L"暂停重放";
        if(action=="update-ref")return L"更新引用";
        if(action=="label")return L"标记位置";
        if(action=="reset")return L"调整重放位置";
        if(action=="merge")return L"合并分支";
        if(action=="noop")return L"空操作";
        return L"请在原工具中核对这一步";
    }
    static std::wstring detail(const Json& entry) {
        auto action=wide(entry.value("action",""));
        auto author=wide(entry.value("author",""));
        return author.empty()?action:author+L"    ·    "+action;
    }
    void select(HWND h,int index) const {
        send(h,QUEUE_STEPS,LB_SETCURSEL,index);
        RECT area{};GetClientRect(GetDlgItem(h,QUEUE_STEPS),&area);
        auto visible=int(area.bottom)/std::max(1,int(send(h,QUEUE_STEPS,LB_GETITEMHEIGHT)));
        send(h,QUEUE_STEPS,LB_SETTOPINDEX,std::max(0,index-visible/2));
        SetFocus(GetDlgItem(h,QUEUE_STEPS));
        selection(h,false);
    }
    void selection(HWND h,bool copy) const {
        size_t index=size_t(send(h,QUEUE_STEPS,LB_GETCURSEL));
        if(index>=entries.size() || task.valid())return;
        const auto& entry=entries.at(index);
        auto sha=wide(entry.value("sha",""));
        enabled(h,IDOK,!sha.empty());
        if(sha.empty())set(h,INFO,L"此步骤没有可核对的提交 ID。队列只读，不会执行任何指令。");
        else if(copy)set(h,INFO,Reader::copyUnicode(h,sha)?L"已复制原提交 ID    "+sha:L"无法写入剪贴板，请重试。");
        else set(h,INFO,L"原提交    "+sha);
    }
    void load(HWND h,int next=-1) {
        if(task.valid())return;
        send(h,QUEUE_STEPS,LB_RESETCONTENT);entries.clear();
        for(int id:{QUEUE_CURRENT,QUEUE_BACK,QUEUE_NEXT,IDOK})enabled(h,id,false);
        set(h,INFO,L"正在核对队列并读取提交…");
        auto request=query;
        if(next>=0)request["page"]=next;
        if(!SetTimer(h,1,35,nullptr)){set(h,INFO,L"无法启动预览，请重新打开队列。");return;}
        try {
            task=std::async(std::launch::async,[root=folder,q=std::move(request)]{return mygh::local(root,q);});
        } catch(...) {KillTimer(h,1);set(h,INFO,L"无法启动预览，请重新打开队列。");}
    }
    void poll(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        KillTimer(h,1);
        auto result=task.get();
        if(returning){EndDialog(h,IDCANCEL);return;}
        if(!result.value("ok",false) || result.value("position",0)!=position || result.value("total",0)!=total) {
            set(h,INFO,wide(result.value("error","队列已变化，请刷新后重试。")));
            set(h,QUEUE_PAGE,L"不可用");SetFocus(GetDlgItem(h,IDCANCEL));return;
        }
        entries=std::move(result.at("rows"));
        currentPage=result.value("currentPage",0);page=result.value("page",0);pages=result.value("pages",1);
        set(h,QUEUE_PAGE,pages>1?L"第 "+std::to_wstring(page+1)+L" / "+std::to_wstring(pages)+L" 页":L"共 "+std::to_wstring(total)+L" 步");
        enabled(h,QUEUE_BACK,page>0);enabled(h,QUEUE_NEXT,page+1<pages);
        enabled(h,QUEUE_CURRENT,true);
        int focus=0;
        for(auto& entry:entries) {
            int n=entry.value("number",0);
            auto name=std::to_wstring(n)+L"  "+status(n)+L"  "+title(entry)+L"  "+detail(entry)+L"  "+wide(entry.value("sha",""));
            auto index=send(h,QUEUE_STEPS,LB_ADDSTRING,0,(LPARAM)name.c_str());
            if(index<0){EndDialog(h,IDCANCEL);return;}
            if(n==position)focus=int(index);
        }
        select(h,focus);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d,const Json& entry) const {
        auto u=[&](int n){return px(h,n);};
        int n=entry.value("number",0);
        bool current=n==position,done=n<position,chosen=d.itemState&ODS_SELECTED;
        auto dc=d.hDC;auto r=d.rcItem;int mid=(r.top+r.bottom)/2;
        auto bg=chosen?highlight:surface;
        auto green=dark?RGB(86,211,100):RGB(26,127,55);
        auto tone=current?accent:done?green:muted;
        fill(dc,r,bg);
        if(chosen)fill(dc,{0,r.top,u(3),r.bottom},accent);
        int x=u(24);
        if(n>1)fill(dc,{x-1,r.top,x+1,mid},n<=position?green:border());
        if(n<total)fill(dc,{x-1,mid,x+1,r.bottom},done?green:border());
        {
            using namespace Gdiplus;
            Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
            SolidBrush inside(rgb(done?tone:bg)),dot(rgb(tone));
            Pen outline(rgb(tone),float(u(2))),tick(rgb(dark?canvas:white),1.6f);
            int radius=u(current || done?7:5);
            g.FillEllipse(&inside,x-radius,mid-radius,2*radius,2*radius);
            g.DrawEllipse(&outline,x-radius,mid-radius,2*radius,2*radius);
            if(current)g.FillEllipse(&dot,x-u(3),mid-u(3),u(6),u(6));
            if(done) {
                Point path[]={{x-u(4),mid},{x-u(1),mid+u(3)},{x+u(4),mid-u(3)}};
                g.DrawLines(&tick,path,3);
            }
        }
        label(dc,{u(46),r.top+u(4),r.right-u(108),mid},title(entry),compactBold,ink);
        label(dc,{u(46),mid,r.right-u(108),r.bottom-u(3)},std::to_wstring(n)+L"    ·    "+detail(entry),smallFont,muted);
        label(dc,{r.right-u(103),r.top+u(4),r.right-u(18),mid},status(n),compactBold,tone,DT_RIGHT);
        label(dc,{r.right-u(103),mid,r.right-u(18),r.bottom-u(3)},wide(entry.value("sha","").substr(0,8)),mono,muted,DT_RIGHT);
        fill(dc,{u(46),r.bottom-1,r.right,r.bottom},border());
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_MEASUREITEM && w==QUEUE_STEPS) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,50);return TRUE;
        }
        auto self=reinterpret_cast<RebaseQueue*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<RebaseQueue*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            fitDialogRows(h,QUEUE_STEPS,self->total);
            styleDialog(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            send(h,INFO,WM_SETFONT,(WPARAM)compactFont,TRUE);
            if(self->query.contains("pickState")) {
                SetWindowTextW(h,L"拣选队列");
                set(h,HEADING,L"正在拣选  ·  "+self->branch);
                set(h,ROUTE_TITLE,L"剩余 "+std::to_wstring(self->total)+L" 项（含当前）    ·    批次起点  "+self->base);
            } else {
                set(h,HEADING,(self->preview?L"变基预览  ·  ":L"正在变基  ·  ")+self->branch);
                set(h,ROUTE_TITLE,L"步骤 "+std::to_wstring(self->position)+L" / "+std::to_wstring(self->total)+
                    L"    ·    基底  "+self->base);
            }
            if(self->total<=50) {
                for(int id:{QUEUE_BACK,QUEUE_NEXT})ShowWindow(GetDlgItem(h,id),SW_HIDE);
                RECT left{};GetWindowRect(GetDlgItem(h,QUEUE_BACK),&left);
                MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&left),2);
                SetWindowPos(GetDlgItem(h,QUEUE_CURRENT),nullptr,left.left,left.top,0,0,SWP_NOSIZE|SWP_NOZORDER);
            }
            self->load(h);SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_TIMER && w==1){self->poll(h);return TRUE;}
        if(msg==WM_DRAWITEM) {
            auto& d=*reinterpret_cast<const DRAWITEMSTRUCT*>(l);
            if(w==QUEUE_PROGRESS) {
                auto bar=d.rcItem;
                fill(d.hDC,bar,border());
                bar.right=MulDiv(d.rcItem.right,self->position,self->total);
                fill(d.hDC,bar,accent);
                bar.right=MulDiv(d.rcItem.right,self->position-1,self->total);
                fill(d.hDC,bar,dark?RGB(63,185,80):RGB(31,136,61));
                return TRUE;
            }
            if(w!=QUEUE_STEPS)return repositoryDivider(w,l);
            if(d.itemID<self->entries.size())self->draw(h,d,self->entries.at(d.itemID));
            return TRUE;
        }
        if(msg==WM_VKEYTOITEM) {
            bool copy=LOWORD(w)=='C' && GetKeyState(VK_CONTROL)<0;
            if(copy)self->selection(h,true);
            SetWindowLongPtrW(h,DWLP_MSGRESULT,copy?-2:-1);return TRUE;
        }
        if(msg!=WM_COMMAND)return FALSE;
        int id=LOWORD(w);
        if(id==IDCANCEL) {
            if(!self->task.valid())EndDialog(h,IDCANCEL);
            else {self->returning=true;ShowWindow(h,SW_HIDE);}
            return TRUE;
        }
        if(self->task.valid())return TRUE;
        if(id==QUEUE_STEPS || id==IDOK)self->selection(h,id==IDOK || HIWORD(w)==LBN_DBLCLK);
        else if(id==QUEUE_CURRENT && self->currentPage==self->page && !self->entries.empty())
            self->select(h,self->position-self->entries.front().value("number",0));
        else if(id==QUEUE_CURRENT)self->load(h);
        else if(id==QUEUE_BACK && self->page>0)self->load(h,self->page-1);
        else if(id==QUEUE_NEXT && self->page+1<self->pages)self->load(h,self->page+1);
        else return FALSE;
        return TRUE;
    }
};
