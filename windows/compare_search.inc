// The history pane owns the native edit and list. Picker supplies the same
// grouping, fuzzy ranking, row geometry and mouse handling as the toolbar.
struct CompareSearch {
    std::unique_ptr<Picker> picker;
    std::vector<std::string> tips;
    std::map<std::string,std::vector<size_t>> byTip;
    std::future<Json> worker;
    std::set<std::string> requested;
    unsigned revision=0,running=0;
    bool scan=false;
    bool inField(HWND h,LPARAM point) const {
        auto area=compareBounds(h,divider.left);
        return PtInRect(&area,POINT{short(LOWORD(point)),short(HIWORD(point))});
    }
    void dismiss(HWND h) {
        if(!picker)return;
        localView.choosing=false;
        ++revision;
        listTips.clear();
        auto list=GetDlgItem(h,PICKER_LIST);
        if(GetCapture()==list)ReleaseCapture();
        picker.reset();tips.clear();byTip.clear();requested.clear();scan=false;
        send(h,PICKER_LIST,LB_RESETCONTENT);
        set(h,COMPARE_QUERY,localMode && localLog?wide(localView.compare):L"");
        send(h,COMPARE_QUERY,EM_SETSEL,0,0);
        arrange(h);
    }
    void begin(HWND h) {
        if(picker || !localMode || !localLog || !localView.canCompare || desktop.busy())return;
        listTips.clear();
        picker.reset(new Picker{LOG_COMPARE});
        auto& view=*picker;
        auto add=[&](const Json& value,const Json& refs,bool remote) {
            auto name=value.get<std::string>();
            if(remote==localView.compareRemote && name==localView.compare)view.current=int(view.entries.size());
            view.entries.push_back(wide(name));
            auto tip=refs.value(name,"");
            if(!tip.empty())byTip[tip].push_back(tips.size());
            tips.push_back(std::move(tip));
        };
        for(const auto& branch:desktop.branches)add(branch,desktop.branchTips,false);
        view.localCount=view.entries.size();
        view.hasRemote=!desktop.trackingNames.empty();
        for(const auto& branch:desktop.trackingNames)add(branch,desktop.trackingTips,true);
        view.prepare();
        localView.choosing=true;
        ++revision;
        filter(h);
    }
    void resizeRows(HWND h) const {
        if(!picker || !localView.choosingBranch())return;
        for(size_t n=0;n<picker->headings.size();++n) {
            int extra=picker->headings[n].empty()?0:picker->headerHeight(h);
            send(h,PICKER_LIST,LB_SETITEMHEIGHT,n,picker->rowHeight(h)+extra);
        }
    }
    void filter(HWND h) {
        if(!picker || !localView.choosingBranch())return;
        listTips.clear();
        picker->filter(h);
        arrange(h);
        scan=true;poll(h);
    }
    void poll(HWND h) {
        if(worker.valid()) {
            if(worker.wait_for(0s)!=std::future_status::ready)return;
            auto reply=worker.get();
            if(picker && running==revision && reply.value("ok",false)) {
                const auto& counts=reply.at("counts");
                for(const auto& [key,count]:counts.items()) {
                    auto group=byTip.find(key);
                    if(group==byTip.end() || !count.is_object())continue;
                    auto value=std::to_wstring(count.value("behind",size_t{}))+L" ↓    "+
                        std::to_wstring(count.value("ahead",size_t{}))+L" ↑";
                    for(auto index:group->second)picker->items[index].description=value;
                }
                InvalidateRect(GetDlgItem(h,PICKER_LIST),nullptr,FALSE);
            }
        }
        if(!scan || !picker || !localView.choosingBranch() || !IsWindowVisible(GetDlgItem(h,PICKER_LIST)))return;
        scan=false;
        RECT area{};GetClientRect(GetDlgItem(h,PICKER_LIST),&area);
        auto batch=Json::array();
        int count=int(send(h,PICKER_LIST,LB_GETCOUNT));
        for(int i=int(send(h,PICKER_LIST,LB_GETTOPINDEX));i>=0 && i<count && batch.size()<16;++i) {
            RECT row{};
            if(send(h,PICKER_LIST,LB_GETITEMRECT,i,(LPARAM)&row)==LB_ERR || row.top>=area.bottom)break;
            auto index=size_t(send(h,PICKER_LIST,LB_GETITEMDATA,i));
            if(index<tips.size() && !tips[index].empty() && requested.insert(tips[index]).second)
                batch.push_back(tips[index]);
        }
        if(batch.empty())return;
        // Only revisit the viewport if there may be another batch, or if a
        // scroll/filter/resize changes it. An idle list does no polling I/O.
        scan=batch.size()==16;
        running=revision;
        Json q={{"op","branchCounts"},{"head",desktop.version.at("head")},
                {"branch",desktop.version.at("branch")},{"tips",std::move(batch)}};
        worker=std::async(std::launch::async,[folder=desktop.path,q=std::move(q)]{return mygh::local(folder,q);});
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        if(picker)picker->draw(h,d);
    }
    void leave(HWND h) {
        dismiss(h);
        SetFocus(GetDlgItem(h,rows.empty()?LOCAL_HISTORY:ITEMS));
    }
    void clear(HWND h) {
        leave(h);
        if(localView.comparing())desktop.compareAction(h,COMPARE_END);
    }
    void accept(HWND h) {
        if(!picker || desktop.busy())return;
        int choice=picker->selectedRow(h);
        if(size_t(choice)>=picker->entries.size())return;
        auto name=toUtf8(picker->entries[choice]);
        bool remote=size_t(choice)>=picker->localCount;
        leave(h);
        desktop.compareHistory(h,name,true,remote);
    }
    void describe(HWND h,int row,bool always) {
        if(!picker || row<0)return;
        auto index=size_t(send(h,PICKER_LIST,LB_GETITEMDATA,row));
        RECT r{};
        if(index>=picker->items.size() || send(h,PICKER_LIST,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR)return;
        auto list=GetDlgItem(h,PICKER_LIST);
        const auto& entry=picker->entries[index];
        auto dc=GetDC(list);
        bool clipped=labelWidth(dc,entry,uiFonts(h).compactFont)+labelWidth(dc,picker->items[index].description,uiFonts(h).smallFont)+px(h,51)>r.right;
        ReleaseDC(list,dc);
        if(!always && !clipped)return;
        listTips.clear();listTips.list=list;listTips.index=row;
        listTips.show(list,row,{px(h,16),r.bottom-px(h,12)},entry+
            (index<picker->localCount?L"    ·    本地":L"    ·    远程跟踪"));
    }
    bool input(HWND h,HWND item,int id,UINT msg,WPARAM w,LPARAM l) {
        if(!picker)return false;
        if(msg==WM_KILLFOCUS && w && HWND(w)!=GetDlgItem(h,COMPARE_QUERY) &&
           HWND(w)!=GetDlgItem(h,PICKER_LIST) && HWND(w)!=GetDlgItem(h,COMPARE_END)) {
            dismiss(h);return false;
        }
        if(id==COMPARE_QUERY) {
            if(msg==WM_CHAR && (w==1 || w==127))return true;
            if(msg==WM_KEYDOWN && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_MENU)>=0) {
                if(w=='A'){send(h,COMPARE_QUERY,EM_SETSEL,0,-1);return true;}
                if(w==VK_BACK) {
                    DWORD first=0,last=0;
                    send(h,COMPARE_QUERY,EM_GETSEL,(WPARAM)&first,(LPARAM)&last);
                    if(first==last && first) {
                        auto query=text(h,COMPARE_QUERY);
                        while(first && query[first-1]==L'/')--first;
                        while(first && query[first-1]!=L'/')--first;
                        send(h,COMPARE_QUERY,EM_SETSEL,first,last);
                    }
                    if(first!=last)send(h,COMPARE_QUERY,EM_REPLACESEL,TRUE,(LPARAM)L"");
                    return true;
                }
            }
        }
        if(id==PICKER_LIST) {
            if(msg==WM_MOUSEWHEEL || msg==WM_VSCROLL || msg==WM_SIZE || msg==WM_KEYDOWN ||
               msg==LB_SETTOPINDEX || msg==LB_SETCURSEL || msg==WM_LBUTTONUP)scan=true;
            if(msg==WM_MOUSELEAVE || msg==WM_MOUSEWHEEL || msg==WM_VSCROLL || msg==WM_LBUTTONDOWN ||
               msg==WM_SIZE || msg==WM_KEYDOWN || (msg==WM_MOUSEMOVE && picker->hot!=picker->hitRow(h,l)))listTips.clear();
            if(msg==WM_MOUSEHOVER && !(w&MK_LBUTTON)){describe(h,picker->hitRow(h,l),false);return true;}
            int result=picker->pointer(h,item,msg,w,l);
            if(result==2)accept(h);
            if(result)return true;
        }
        if(msg==WM_CHAR && (w==VK_RETURN || w==VK_ESCAPE))return true;
        if(msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN)return false;
        bool arrow=(w==VK_DOWN || w==VK_UP) && id!=COMPARE_END;
        if(w!=VK_ESCAPE && w!=VK_RETURN && w!=VK_F1 && !arrow)return false;
        if(msg==WM_GETDLGCODE)return true;
        if(w==VK_ESCAPE || (w==VK_RETURN && id==COMPARE_END))clear(h);
        else if(w==VK_RETURN)accept(h);
        else {
            int row=int(send(h,PICKER_LIST,LB_GETCURSEL)),count=int(send(h,PICKER_LIST,LB_GETCOUNT));
            if(w==VK_F1)describe(h,row,true);
            else if(count>0) {
                listTips.clear();
                send(h,PICKER_LIST,LB_SETCURSEL,(row+(w==VK_DOWN?1:count-1))%count);
            }
        }
        return true;
    }
} compareSearch;
void dismissCompareSearch(HWND h) {compareSearch.dismiss(h);}
void focusCompareSearch(HWND h) {
    if(!localMode || desktop.busy() || !localView.canCompare)return;
    if(!localLog) {
        desktop.searchAfterHistory=true;
        desktop.command(h,LOCAL_HISTORY,0);
        return;
    }
    SetFocus(GetDlgItem(h,COMPARE_QUERY));
    compareSearch.begin(h);
    send(h,COMPARE_QUERY,EM_SETSEL,0,-1);
}
