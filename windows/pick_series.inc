std::wstring seriesDetail(const Json& step) {
    std::wstring detail;
    if(step.contains("from"))detail=(step.value("moved",false)?L"移动  ·  原第 ":L"原第 ")+
        std::to_wstring(step.value("from",0))+L" 行  ·  ";
    if(step.value("merge",false))detail+=L"第一父提交  ·  ";
    if(step.value("empty",false))detail+=L"保留空提交  ·  ";
    if(auto count=step.value("resolved",0))detail+=L"已解决 "+std::to_wstring(count)+L" 个冲突  ·  ";
    return detail+wide(step.value("author",""));
}
void drawSeriesStep(HWND h,const DRAWITEMSTRUCT& d,const Json& step) {
    auto r=d.rcItem;
    auto u=[&](int n){return px(h,n);};
    auto dc=d.hDC;
    int mid=(r.top+r.bottom)/2;
    bool picked=(d.itemState&ODS_SELECTED)!=0,active=picked && GetFocus()==d.hwndItem;
    auto secondary=active?white:muted;
    fill(dc,r,active?blue:picked?highlight:surface);
    if(step.value("moved",false))fill(dc,{0,r.top,u(3),r.bottom},active?white:accent);
    label(dc,{u(6),r.top,u(33),r.bottom},std::to_wstring(d.itemID+1),compactFont,secondary,DT_CENTER);
    label(dc,{u(40),r.top+u(3),r.right-u(92),mid},wide(step.value("title","")),compactBold,active?white:ink);
    label(dc,{u(40),mid,r.right-u(12),r.bottom-u(3)},seriesDetail(step),smallFont,secondary);
    label(dc,{r.right-u(90),r.top+u(3),r.right-u(14),mid},wide(step.value("sha","").substr(0,8)),mono,secondary,DT_RIGHT);
    if(!active)fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
}
INT_PTR CALLBACK seriesProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_MEASUREITEM && w==SERIES_LIST) {
        reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,44);
        return TRUE;
    }
    auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        q=reinterpret_cast<Json*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        const auto& steps=q->at("review").at("steps");
        // Match short selections to whole rows before decorating native fields.
        auto list=GetDlgItem(h,SERIES_LIST);
        RECT area{},frame{};
        GetWindowRect(list,&area);MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&area),2);
        int itemHeight=int(send(h,SERIES_LIST,LB_GETITEMHEIGHT));
        int capacity=int(area.bottom-area.top)/std::max(1,itemHeight);
        if(itemHeight>0 && capacity>0 && steps.size()<=size_t(capacity)) {
            int used=int(steps.size())*itemHeight;
            int gap=area.bottom-area.top-used;
            SetWindowPos(list,nullptr,0,0,area.right-area.left,used,SWP_NOMOVE|SWP_NOZORDER);
            for(auto item=GetWindow(h,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT)) {
                RECT r{};GetWindowRect(item,&r);MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);
                if(r.top>=area.bottom)SetWindowPos(item,nullptr,r.left,r.top-gap,0,0,SWP_NOSIZE|SWP_NOZORDER);
            }
            GetWindowRect(h,&frame);
            SetWindowPos(h,nullptr,frame.left,frame.top+gap/2,frame.right-frame.left,frame.bottom-frame.top-gap,SWP_NOZORDER);
        }
        styleDialog(h);
        auto count=std::to_wstring(steps.size());
        auto branch=q->at("version").value("branch","");
        bool creating=q->contains("createBase");
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,MERGE_NOTE,WM_SETFONT,(WPARAM)smallFont,TRUE);
        bool reorder=q->value("action","")=="reorder";
        bool rebase=q->value("action","")=="rebase";
        if(rebase) {
            SetWindowTextW(h,L"确认变基");
            set(h,HEADING,L"将 "+wide(branch)+L" 变基到 "+wide(q->value("target","")));
            set(h,ROUTE_TITLE,L"当前  "+wide(q->at("version").value("head","").substr(0,8))+
                L"    ·    新基底  "+wide(q->value("targetHead","").substr(0,8)));
            set(h,MERGE_NOTE,L"从旧到新重放 "+count+L" 个提交，保留原作者和完整说明");
        } else if(reorder) {
            SetWindowTextW(h,L"确认提交顺序");
            set(h,HEADING,L"重新排列提交    ·    "+wide(branch));
            set(h,ROUTE_TITLE,L"移动 "+std::to_wstring(q->at("selection").size())+L" 个提交    ·    将改写 "+count+L" 个提交");
            set(h,MERGE_NOTE,L"新顺序从上到下由新到旧，保留原作者和完整提交说明");
        } else {
            set(h,HEADING,(creating?L"新建并拣选到  ":L"拣选到  ")+wide(q->value("target","")));
            auto base=wide(q->value("createBase",q->value("target","")));
            if(base.empty())base=L"最早所选提交的父提交";
            set(h,ROUTE_TITLE,L"来源  "+wide(q->value("compare",branch))+L"    ·    起点  "+base+
                L"  "+wide(q->value("targetHead","").substr(0,8)));
            set(h,MERGE_NOTE,count+L" 个提交    ·    从旧到新，保留原作者和提交说明");
        }
        for(const auto& step:steps) {
            auto accessible=wide(step.value("title",""))+L"  "+seriesDetail(step)+L"  "+wide(step.value("sha",""));
            if(send(h,SERIES_LIST,LB_ADDSTRING,0,(LPARAM)accessible.c_str())<0) {
                EndDialog(h,IDCANCEL);return TRUE;
            }
        }
        size_t focus=0;
        if(reorder)while(focus<steps.size() && !steps.at(focus).value("moved",false))++focus;
        send(h,SERIES_LIST,LB_SETCURSEL,focus);
        set(h,AUTHOR_NAME,wide(q->value("author","")));set(h,AUTHOR_EMAIL,wide(q->value("email","")));
        set(h,INFO,rebase?L"将改写当前分支并更新工作区，不会推送。可在分支菜单中撤销。":reorder?L"只改写本地历史。文件和暂存区保持不变，可在最新提交的菜单中撤销。":
            q->at("target")==branch?L"更新当前分支和工作区。不会推送。":
            q->value("switch",true)?L"完成后切换到目标分支。不会推送。":L"保留当前分支和工作区。不会推送。");
        set(h,IDOK,rebase?L"确认变基":reorder?L"确认重排":L"拣选 "+count+L" 个提交");
        SetFocus(GetDlgItem(h,SERIES_LIST));return FALSE;
    }
    if(msg==WM_DRAWITEM) {
        if(w!=SERIES_LIST)return repositoryDivider(w,l);
        auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if(q && d.itemID<q->at("review").at("steps").size())
            drawSeriesStep(h,d,q->at("review").at("steps").at(d.itemID));
        return TRUE;
    }
    if(msg!=WM_COMMAND || !q)return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK)return FALSE;
    CoAuthor identity{trimCommitField(text(h,AUTHOR_NAME)),trimCommitField(text(h,AUTHOR_EMAIL))};
    if(!identity.valid()){set(h,INFO,L"请核对提交者姓名和邮箱。");return TRUE;}
    (*q)["author"]=toUtf8(identity.name);(*q)["email"]=toUtf8(identity.email);
    (*q)["op"]=q->value("action","")=="rebase"?"rebase":q->value("action","")=="reorder"?"reorder":"replay";(*q)["confirmed"]=true;
    EndDialog(h,IDOK);return TRUE;
}
bool reviewSeries(HWND h,Json& q,Json& plan) {
    if(plan.contains("conflictSha")) {
        if(!resolveFiles(h,q,plan))return false;
        auto& reply=q["resolutions"][plan.at("conflictSha").get<std::string>()];
        reply["baseTree"]=plan.at("baseTree");
        reply["answers"]=std::move(q.at("answers"));q.erase("answers");
        return true;
    }
    q["review"]=std::move(plan.at("review"));
    return DialogBoxParamW(app,MAKEINTRESOURCEW(SERIES_DIALOG),h,seriesProc,(LPARAM)&q)==IDOK;
}
