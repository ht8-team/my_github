#include "check_actions.inc"
// The dialog owns its request and never changes the active profile. A new
// head atomically replaces the old snapshot, including the expanded rows.
struct CheckPopover {
    BranchTarget target{desktop.version.value("branch","")};
    std::string source=desktop.origin.value("repo",""),base=desktop.contributionRepo(),ref=target.upstream();
    std::string number=branchPulls.current()->number,url=target.pullUrl()+"/checks";
    Json query={{"op","pullChecks"},{"repo",base},{"number",number},{"headRepo",source},{"headRef",ref}};
    Json data;
    std::future<Json> task;
#ifdef MYGH_SCREEN_FIXTURE
    std::promise<Json> simulated;
    Json simulatedPlan;
#endif
    ULONGLONG next=0;
    bool failed=false,retired=false;
    int pressed=-1;
    std::set<std::string> expanded;
    struct Row {
        std::string id,state;
        int step;
        bool expandable;
        std::wstring title,note;
    };
    std::vector<Row> rows;
    std::wstring hint;
    int passed=0,pending=0,errors=0;
    bool bound() const {
        return selected>=0 && !accounts.at(selected).contains("sshRepo") && target.matches() &&
            source==desktop.origin.value("repo","") && base==desktop.contributionRepo() && ref==target.upstream();
    }
#include "check_commands.inc"
    void layout(HWND h) const {
        auto owner=GetParent(h);
        auto unit=[&](int n){return px(owner,n);};
        auto button=GetDlgItem(owner,BRANCH_PICK);
        RECT anchor{};GetWindowRect(button,&anchor);
        MONITORINFO m{sizeof m};
        GetMonitorInfoW(MonitorFromWindow(button,MONITOR_DEFAULTTONEAREST),&m);
        RECT work=m.rcWork;
        int width=std::min<int>(unit(440),work.right-work.left-2);
        int header=unit(68),footer=unit(76),row=unit(32);
        int height=std::min<int>(row*std::clamp<int>(int(rows.size()),3,10),
            std::max<int>(row,work.bottom-std::max<LONG>(work.top,anchor.bottom)-header-footer-2));
        int total=header+height+footer;
        int x=std::clamp<int>(anchor.right-width+unit(12),work.left,work.right-width-2);
        int y=std::max<int>(work.top,std::min<int>(anchor.bottom,work.bottom-total-2));
        SetWindowPos(h,nullptr,x,y,width+2,total+2,SWP_NOZORDER|SWP_NOACTIVATE);
        auto move=[&](int id,int x0,int y0,int w,int ht){MoveWindow(GetDlgItem(h,id),x0,y0,w,ht,TRUE);};
        move(CI_SUMMARY,0,0,width,header);
        move(CI_LIST,0,header,width,height);
        move(INFO,unit(14),header+height+unit(5),width-unit(28),unit(20));
        int top=total-unit(40);
        int gap=unit(8),space=width-unit(24)-3*gap;
        int refresh=space*17/100,rerun=space*27/100,pulls=space*25/100;
        int left=unit(12);
        move(CI_REFRESH,left,top,refresh,unit(28));left+=refresh+gap;
        move(CI_RERUN,left,top,rerun,unit(28));left+=rerun+gap;
        move(BRANCH_PULLS,left,top,pulls,unit(28));left+=pulls+gap;
        move(PULL_WEB,left,top,width-unit(12)-left,unit(28));
    }
    static std::wstring duration(int seconds) {
        if(seconds<0)return {};
        if(seconds<60)return std::to_wstring(seconds)+L" 秒";
        return std::to_wstring(seconds/60)+L" 分 "+std::to_wstring(seconds%60)+L" 秒";
    }
    static int rank(const std::string& state) {
        if(state=="failure" || state=="attention")return 0;
        if(state=="pending")return 1;
        if(state=="success")return 3;
        return 2;
    }
    void rebuild(HWND h,bool reset=false) {
        auto pos=size_t(send(h,CI_LIST,LB_GETCURSEL));
        int top=reset?0:int(send(h,CI_LIST,LB_GETTOPINDEX)),focus=0;
        Row previous{};
        if(!reset && pos<rows.size())previous=rows[pos];
        rows.clear();
        if(reset)expanded.clear();
        passed=pending=errors=0;
        if(data.contains("items"))for(auto& item:data.at("items")) {
            auto id=item.value("id",""),state=item.value("state","");
            int count=item.value("stepCount",0);
            auto shown=item.contains("steps")?item.at("steps").size():0;
            auto note=checkLabel(state);
            if(size_t(count)>shown)note=displayCount(shown)+L"/"+displayCount(count)+L" 步";
            rows.push_back({id,state,-1,shown!=0,wide(item.value("name","")),note});
            passed+=state=="success";pending+=state=="pending";errors+=rank(state)==0;
            if(!shown || !expanded.contains(id))continue;
            for(auto& step:item.at("steps")) {
                auto status=step.value("state","");
                auto time=duration(step.value("seconds",-1));
                rows.push_back({id,status,step.at("number").get<int>(),false,wide(step.value("name","")),
                    time.empty()?checkLabel(status):time});
            }
        }
        send(h,CI_LIST,WM_SETREDRAW,FALSE);
        send(h,CI_LIST,LB_RESETCONTENT);
        for(size_t i=0;i<rows.size();++i) {
            auto& row=rows[i];
            if(previous.id==row.id && (row.step<0 || previous.step==row.step))focus=int(i);
            auto title=row.title+L"  "+checkLabel(row.state);
            if(row.expandable)title+=expanded.contains(row.id)?L"  已展开":L"  已折叠";
            send(h,CI_LIST,LB_ADDSTRING,0,(LPARAM)title.c_str());
        }
        // Give empty states a real accessible list item as well.
        if(rows.empty()) {
            hint=retired?L"请求已关闭或来源已变更，请重新查看拉取请求":
                failed?L"请检查网络和账号权限，再按 F5 重试":
                data.is_null()?L"正在从 GitHub 获取检查…":L"此提交还没有可显示的检查";
            send(h,CI_LIST,LB_ADDSTRING,0,(LPARAM)hint.c_str());
        }
        layout(h);
        send(h,CI_LIST,LB_SETTOPINDEX,std::max(0,std::min(top,int(rows.size())-1)));
        send(h,CI_LIST,LB_SETCURSEL,focus);
        send(h,CI_LIST,WM_SETREDRAW,TRUE);
        InvalidateRect(GetDlgItem(h,CI_LIST),nullptr,TRUE);
        buttons(h);
    }
    void status(HWND h) const {
        bool busy=task.valid();
        auto state=data.is_null()?"loading":data.value("state","");
        auto title=retired?L"分支关联已失效":failed?(data.is_null()?L"无法获取检查":L"刷新失败 · 上次结果"):
            state=="success"?L"检查通过":state=="failure"?L"检查失败":state=="pending"?L"检查进行中":checkLabel(state);
        auto total=data.is_null()?0:data.value("total",0);
        std::wstring info;
        if(writing)info=L"正在核对并提交重跑请求，关闭窗口不会撤回";
        else if(!busy && !failed && !retired && !notice.empty())info=notice;
        else if(busy)info=L"正在更新检查…";
        else if(failed)info=L"请核对网络和读取权限，按 F5 重试";
        else if(retired)info=L"原关联已移除";
        else if(total && data.at("items").size()<size_t(total))
            info=L"仅显示前 "+displayCount(data.at("items").size())+L" / "+displayCount(total)+L" 项，完整结果见 GitHub";
        else if(next)info=L"每 30 秒自动刷新    ·    F5 立即刷新";
        else info=rows.empty()?L"按 F5 刷新":L"单击或按 Enter 展开步骤    ·    F5 刷新";
        set(h,INFO,info);
        set(h,CI_SUMMARY,L"#"+wide(number)+L"   "+title);
        InvalidateRect(GetDlgItem(h,CI_SUMMARY),nullptr,FALSE);
        enabled(h,CI_REFRESH,!busy && !retired);
        enabled(h,PULL_WEB,!retired);
        buttons(h);
        set(h,CI_REFRESH,writing?L"提交中…":failed?L"重试":busy?L"刷新中…":L"刷新");
    }
    void start(HWND h) {
        if(task.valid() || retired || confirming)return;
        if(!bound()){EndDialog(h,IDCANCEL);return;}
        next=0;
#ifdef MYGH_SCREEN_FIXTURE
        simulated=std::promise<Json>{};task=simulated.get_future();
#else
        task=::request(accounts.at(selected),query);
#endif
        status(h);
    }
    void poll(HWND h) {
        if(confirming)return;
        if(!bound()){EndDialog(h,IDCANCEL);return;}
        if(next && GetTickCount64()>=next){start(h);return;}
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        auto reply=task.get();
        if(writing){submitted(h,reply);return;}
        failed=!reply.value("ok",false);
        if(failed){if(data.is_null())rebuild(h);status(h);return;}
        auto badge=branchPulls.current();
        bool sync=badge && badge->count==1 && badge->number==number;
        retired=reply.value("retired",false);
        if(retired) {
            if(sync)branchPulls.refresh(GetParent(h),ref);
            data=nullptr;follow(true);rebuild(h,true);
        } else {
            bool changed=data.is_null() || data.at("sha")!=reply.at("sha");
            data=std::move(reply);
            if(data.contains("items")) {
                auto& items=data.at("items");
                std::stable_sort(items.begin(),items.end(),[](const Json& a,const Json& b){
                    return rank(a.value("state",""))<rank(b.value("state",""));
                });
            }
            rebuild(h,changed);
            if(pending || data.at("state")=="pending")next=GetTickCount64()+30000;
            follow(changed);
            if(sync) {
                auto& entry=branchPulls.entries.at(ref);
                entry.sha=data.value("sha","");entry.state=data.value("state","");
                branchPulls.invalidate(GetParent(h));
            }
        }
        status(h);
    }
    void toggle(HWND h,UINT key) {
        auto index=size_t(send(h,CI_LIST,LB_GETCURSEL));
        if(index>=rows.size())return;
        auto& row=rows[index];
        if(row.step>=0 && key==VK_LEFT) {
            while(index && rows[index].step>=0)--index;
            send(h,CI_LIST,LB_SETCURSEL,index);buttons(h);return;
        }
        if(!row.expandable)return;
        if(expanded.contains(row.id)) {
            if(key==VK_RIGHT)return;
            expanded.erase(row.id);
        } else {
            if(key==VK_LEFT)return;
            expanded.insert(row.id);
        }
        rebuild(h);
    }
    void summary(HWND h,const DRAWITEMSTRUCT& d) const {
        auto u=[&](int n){return px(h,n);};
        HDC dc=d.hDC;
        auto box=d.rcItem;
        fill(dc,box,surface);fill(dc,{0,box.bottom-1,box.right,box.bottom},border());
        int total=data.is_null()?0:data.value("total",0);
        auto state=data.is_null()?"loading":data.value("state","");
        {
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            float angle=-90;
            auto arc=[&](int count,COLORREF color) {
                if(!count)return;
                Gdiplus::Pen pen(rgb(color),float(u(3)));
                float sweep=360.f*count/std::max(1,total);
                g.DrawArc(&pen,float(u(18)),float(u(18)),float(u(30)),float(u(30)),angle,sweep);
                angle+=sweep;
            };
            arc(total?total:1,border());angle=-90;
            arc(passed,dark?RGB(63,185,80):RGB(26,127,55));
            arc(pending,dark?RGB(227,179,65):RGB(191,135,0));
            arc(errors,dark?RGB(248,81,73):RGB(207,34,46));
        }
        checkIcon(dc,u(25),u(25),u(16),failed?"unknown":state);
        label(dc,{u(61),u(9),box.right-u(14),u(34)},text(h,CI_SUMMARY),heading,ink);
        std::wstring line;
        if(total) {
            line=displayCount(total)+L" 项检查";
            if(errors)line+=L"    "+displayCount(errors)+L" 项异常";
            if(pending)line+=L"    "+displayCount(pending)+L" 项进行中";
            if(passed)line+=L"    "+displayCount(passed)+L" 项通过";
        } else line=wide(base);
        label(dc,{u(61),u(34),box.right-u(96),u(56)},line,smallFont,muted);
        if(!data.is_null())label(dc,{box.right-u(94),u(34),box.right-u(16),u(56)},
            wide(data.value("sha","").substr(0,8)),mono,muted,DT_RIGHT);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        if(d.itemID==UINT(-1))return;
        auto u=[&](int n){return px(h,n);};
        auto r=d.rcItem;
        auto dc=d.hDC;
        if(rows.empty()) {
            fill(dc,r,surface);
            label(dc,r,hint,smallFont,muted,DT_CENTER);return;
        }
        if(d.itemID>=rows.size())return;
        auto& row=rows[d.itemID];
        bool step=row.step>=0,focus=(d.itemState&ODS_SELECTED) && GetFocus()==d.hwndItem;
        fill(dc,r,focus?highlight:step?canvas:surface);
        int mid=(r.top+r.bottom)/2;
        if(row.expandable) {
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::Pen p(rgb(muted),1.6f);
            g.TranslateTransform(float(u(18)),float(mid));
            if(expanded.contains(row.id))g.RotateTransform(90);
            g.DrawLine(&p,-u(2),-u(4),u(2),0);g.DrawLine(&p,u(2),0,-u(2),u(4));
        }
        int x=u(step?51:32);
        checkIcon(dc,x,mid-u(7),u(14),row.state);
        int right=r.right-u(16),note=right-std::max(u(50),labelWidth(dc,row.note,smallFont));
        label(dc,{x+u(22),r.top,note-u(10),r.bottom},row.title,step?smallFont:compactBold,ink);
        label(dc,{note,r.top,right,r.bottom},row.note,smallFont,muted,DT_RIGHT);
        if(focus)fill(dc,{0,r.top,u(3),r.bottom},accent);
    }
};
LRESULT CALLBACK checkKeys(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR ptr) {
    auto self=reinterpret_cast<CheckPopover*>(ptr);
    auto h=GetParent(item);
    bool list=GetDlgCtrlID(item)==CI_LIST;
    bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
    if(w==VK_F5 || (list && ctrl && w=='C') || (list && (w==VK_RETURN || w==VK_LEFT || w==VK_RIGHT || w==VK_SPACE))) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN) {
            if(w==VK_F5)self->start(h);
            else if(!(l&(1L<<30))) {
                if(ctrl && (w=='C' || w==VK_RETURN))SendMessageW(h,WM_COMMAND,w=='C'?CI_COPY:CI_OPEN,0);
                else self->toggle(h,UINT(w));
            }
            return 0;
        }
    }
    if(list && msg==WM_CONTEXTMENU){self->menu(h,l);return 0;}
    if(list && (msg==WM_CANCELMODE || msg==WM_CAPTURECHANGED))self->pressed=-1;
    if(list && (msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP)) {
        auto row=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
        RECT box{};
        int index=LOWORD(row);
        if(HIWORD(row) || SendMessageW(item,LB_GETITEMRECT,index,(LPARAM)&box)==LB_ERR ||
           !PtInRect(&box,POINT{short(LOWORD(l)),short(HIWORD(l))}))index=-1;
        if(msg==WM_LBUTTONDOWN)self->pressed=index;
        else {
            int down=std::exchange(self->pressed,-1);
            auto result=DefSubclassProc(item,msg,w,l);
            if(index>=0 && down==index && index==send(h,CI_LIST,LB_GETCURSEL))self->toggle(h,VK_RETURN);
            return result;
        }
    }
    return DefSubclassProc(item,msg,w,l);
}
INT_PTR CALLBACK checkPopoverProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto self=reinterpret_cast<CheckPopover*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        SetWindowLongPtrW(h,DWLP_USER,l);
        self=reinterpret_cast<CheckPopover*>(l);
        styleDialog(h);
        for(int id:{CI_LIST,CI_REFRESH,CI_RERUN,BRANCH_PULLS,PULL_WEB})SetWindowSubclass(GetDlgItem(h,id),checkKeys,1,l);
        send(h,CI_LIST,LB_SETITEMHEIGHT,0,px(h,32));
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        self->rebuild(h);self->start(h);
        if(!SetTimer(h,1,100,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        SetFocus(GetDlgItem(h,CI_LIST));return FALSE;
    }
    if(!self)return FALSE;
    if(msg==WM_TIMER && w==1){self->poll(h);return TRUE;}
    if(msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE && !self->confirming && IsWindowVisible(h)){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg==WM_DRAWITEM && (w==CI_SUMMARY || w==CI_LIST)) {
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if(w==CI_SUMMARY)self->summary(h,item);else self->draw(h,item);
        return TRUE;
    }
    if(msg==WM_COMMAND) {
        auto id=LOWORD(w);
        if(id==CI_LIST && HIWORD(w)==LBN_SELCHANGE){self->buttons(h);return TRUE;}
        if(id==CI_REFRESH){self->start(h);return TRUE;}
        if(id==CI_RERUN){self->rerun(h);return TRUE;}
        if(id==CI_COPY && self->chosen(h) && self->bound()) {
            set(h,INFO,Reader::copyUnicode(h,wide(self->location(h)))?L"已复制 GitHub 链接":L"无法写入剪贴板，请重试");
            return TRUE;
        }
        if((id==CI_PR || id==CI_OPEN || id==PULL_WEB) && !self->retired) {
            self->destination=id==CI_PR?self->url:self->location(h);
            EndDialog(h,PULL_WEB);return TRUE;
        }
        if(id==BRANCH_PULLS || id==IDCANCEL){EndDialog(h,id);return TRUE;}
    }
    return FALSE;
}
void showBranchChecks(HWND h) {
    if(desktop.busy() || !branchPulls.canInspect())return;
    CheckPopover state;
    if(state.ref.empty() || !state.bound())return;
    auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(CI_DIALOG),h,checkPopoverProc,(LPARAM)&state);
    if(state.task.valid())jobs.push_back({0,std::move(state.task)});
    if(!state.bound())return;
    if(state.writing)set(h,STATUS,L"已发起重跑请求，请稍后查看 GitHub 检查，确认前不要重复提交");
    if(result==BRANCH_PULLS)pickLocal(h,BRANCH_PICK,state.ref);
    if(result==PULL_WEB && !state.retired && !state.destination.empty() && !browser(h,state.destination))set(h,STATUS,L"无法打开默认浏览器");
}
