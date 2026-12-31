#include "drop_branches.inc"
void HistoryDrag::begin(HWND h,int index,bool keys) {
    cancel(h);
    auto item=GetDlgItem(h,ITEMS);
    listTips.clear();
    SetFocus(item);
    source=localView.commits.contains(index)?localView.commits.rows:std::set<int>{index};
    pressed=index;opened=generation;status=text(h,STATUS);
    mode=keys?Keyboard:Pressed;
    if(keys) {
        set(h,STATUS,L"重排 "+std::to_wstring(source.size())+L" 个提交    ·    ↑ ↓ 选择插入位置    ·    Enter 预览    ·    Esc 取消");
        InvalidateRect(item,nullptr,FALSE);
    } else {
        SetCapture(item);
        if(GetCapture()!=item)cancel(h);
    }
}
void HistoryDrag::move(HWND h,POINT pt) {
    pointer=pt;
    auto list=GetDlgItem(h,ITEMS);
    RECT area{},r{};GetClientRect(list,&area);
    int oldSlot=slot,oldTarget=target;
    slot=target=-1;
    bool wasOpen=panel!=nullptr;
    if(canPick() && hoverBranch(h,pt)) {
        if(oldSlot>=0 || oldTarget>=0)InvalidateRect(list,nullptr,FALSE);
        return;
    }
    if(allowed() && PtInRect(&area,pt)) {
        auto hit=send(h,ITEMS,LB_ITEMFROMPOINT,0,MAKELPARAM(pt.x,pt.y));
        int i=LOWORD(hit);
        if(!HIWORD(hit) && size_t(i)<rows.size() && send(h,ITEMS,LB_GETITEMRECT,i,(LPARAM)&r)!=LB_ERR) {
            int edge=std::max(1,int(r.bottom-r.top)/5);
            if(pt.y>=r.top && pt.y<r.top+edge)slot=i;
            else if(pt.y>=r.bottom-edge && pt.y<r.bottom+edge)slot=i+1;
            else if(PtInRect(&r,pt) && (!source.contains(i) || source.size()>1))target=i;
        }
    }
    if(slot>=0 && size_t(*source.rbegin()-*source.begin()+1)==source.size() &&
       slot>=*source.begin() && slot<=*source.rbegin()+1)slot=-1;
    SetCursor(LoadCursorW(nullptr,slot>=0 || target>=0?IDC_HAND:IDC_NO));
    if(!wasOpen && oldSlot==slot && oldTarget==target)return;
    if(slot>=0)set(h,STATUS,L"松开预览重排    ·    移动 "+std::to_wstring(source.size())+L" 个提交    ·    Esc 取消");
    else if(target>=0)set(h,STATUS,L"松开预览压缩到 "+wide(rows.at(target).value("sha","").substr(0,8))+L"    ·    Esc 取消");
    else set(h,STATUS,hint());
    InvalidateRect(list,nullptr,FALSE);
}
void HistoryDrag::keyMove(HWND h,int key) {
    int count=int(rows.size());
    int next=slot<0?*source.begin():slot;
    bool up=key==VK_UP || key==VK_HOME;
    if(key==VK_HOME)next=0;
    else if(key==VK_END)next=count;
    else if(up) {
        while(next>0 && source.contains(next-1))--next;
        if(next>0)--next;
    } else {
        while(next<count && source.contains(next))++next;
        if(next<count)++next;
    }
    int top=int(send(h,ITEMS,LB_GETTOPINDEX)),height=int(send(h,ITEMS,LB_GETITEMHEIGHT));
    RECT area{};GetClientRect(GetDlgItem(h,ITEMS),&area);
    int page=std::max(1,int(area.bottom)/std::max(1,height));
    if(next<=top)send(h,ITEMS,LB_SETTOPINDEX,std::max(0,next-1));
    else if(next>=top+page)send(h,ITEMS,LB_SETTOPINDEX,std::min(count-1,next)-page+1);
    slot=next;
    auto where=slot==0?std::wstring(L"列表顶部"):L"第 "+std::to_wstring(slot)+L" 行之后";
    set(h,STATUS,L"插入到"+where+L"    ·    ↑ ↓ 调整位置    ·    Enter 预览    ·    Esc 取消");
    InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);
}
void HistoryDrag::finish(HWND h) {
    auto indices=source;
    int gap=slot,onto=target;
    bool pr=panel && pulls.active;
    bool create=panel && !pr && overNew && offerNew;
    Json branch=panel && over>=0?targets().at(over):Json(nullptr);
    bool picking=create || branch.is_object();
    bool changeBranch=GetKeyState(VK_SHIFT)<0;
    bool valid=opened==generation && !desktop.busy() && !indices.empty() && size_t(*indices.rbegin())<rows.size() &&
        (picking?canPick() && (!pr || pulls.current()):allowed() && (gap>=0 || onto>=0));
    cancel(h);
    if(!valid)return;
    Json request={{"version",desktop.version},{"author",desktop.author},{"email",desktop.email},{"selection",Json::array()}};
    if(picking) {
        auto folder=desktop.path,owner=recentOwner();
        request=desktop.replayRequest(true,indices);
        if(!request.is_object())return;
        if(create) {
            request["targets"]=desktop.pickTargets();
            if(!pickDestination(h,request,true,changeBranch))return;
            request.erase("targets");
        } else if(pr) {
            if(!pickPull(h,branch,request,changeBranch))return;
        } else {
            request["target"]=branch.at("name");request["targetHead"]=branch.at("tip");
            request["switch"]=branch.at("name")!=desktop.version.at("branch") && changeBranch;
        }
        if(!create && request.value("parents",0)>1 &&
           DialogBoxParamW(app,MAKEINTRESOURCEW(REVERT_PARENT_DIALOG),h,revertParentProc,(LPARAM)&request)!=IDOK)return;
        if(opened!=generation || desktop.busy() || !canPick() || folder!=desktop.path ||
           owner!=recentOwner() || request.at("version")!=desktop.version)return;
    } else if(onto>=0) {
        indices.insert(onto);
        if(indices.size()<2)return;
        request.update({{"op","squashPreview"},{"action","squash"},{"onto",rows.at(onto).at("sha")}});
    } else {
        // Skip dragged rows when translating a display gap to a stable SHA.
        while(gap>0 && indices.contains(gap-1))--gap;
        if(gap==*indices.begin() && size_t(*indices.rbegin()-*indices.begin()+1)==indices.size()) {
            set(h,STATUS,L"提交顺序没有变化");return;
        }
        request.update({{"op","reorderPreview"},{"action","reorder"},{"before",gap?rows.at(gap-1).value("sha",""):""}});
    }
    if(!picking)for(int i:indices)request["selection"].push_back(rows.at(i).at("sha"));
    if(desktop.task.valid()) {
        desktop.dropGeneration=generation;desktop.queuedDrop=std::move(request);
    } else {
        desktop.pendingReplay=request;desktop.start(h,std::move(request));
    }
}
bool HistoryDrag::input(HWND h,HWND item,UINT msg,WPARAM w,LPARAM l) {
    if(mode!=Idle && (opened!=generation || msg==WM_CANCELMODE || msg==WM_KILLFOCUS ||
       msg==WM_DESTROY || msg==LB_RESETCONTENT || msg==WM_RBUTTONDOWN || msg==WM_CONTEXTMENU ||
       (msg==WM_SHOWWINDOW && !w) || (msg==WM_ENABLE && !w) ||
       (msg==WM_CAPTURECHANGED && mode!=Keyboard) || !draggable() || desktop.busy())) {
        cancel(h);return false;
    }
    if(mode!=Idle && msg==WM_GETDLGCODE && (w==VK_ESCAPE || (mode==Keyboard &&
       (w==VK_RETURN || w==VK_UP || w==VK_DOWN || w==VK_HOME || w==VK_END))))return true;
    if(mode!=Idle && msg==WM_KEYDOWN) {
        if(w==VK_ESCAPE){cancel(h);return true;}
        if(mode==Dragging && w==VK_SHIFT)return true;
        if(mode==Keyboard) {
            if(w==VK_UP || w==VK_DOWN || w==VK_HOME || w==VK_END){keyMove(h,int(w));return true;}
            if(w==VK_RETURN){if(slot>=0)finish(h);return true;}
        }
        cancel(h);return false;
    }
    if(msg==WM_LBUTTONDOWN) {
        cancel(h);
        if((w&(MK_CONTROL|MK_SHIFT)) || !draggable() || desktop.busy())return false;
        auto hit=send(h,ITEMS,LB_ITEMFROMPOINT,0,l);
        int row=LOWORD(hit);
        RECT r{};
        down={short(LOWORD(l)),short(HIWORD(l))};
        if(HIWORD(hit) || size_t(row)>=rows.size() || send(h,ITEMS,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR ||
           !PtInRect(&r,down))return false;
        begin(h,row,false);
        return mode==Pressed;
    }
    if(mode!=Pressed && mode!=Dragging)return false;
    if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONUP) {
        POINT pt{short(LOWORD(l)),short(HIWORD(l))};
        if(mode==Pressed && (std::abs(pt.x-down.x)>=GetSystemMetricsForDpi(SM_CXDRAG,GetDpiForWindow(item)) ||
           std::abs(pt.y-down.y)>=GetSystemMetricsForDpi(SM_CYDRAG,GetDpiForWindow(item)))) {
            mode=Dragging;
            set(h,STATUS,hint());
            SetTimer(item,47,110,nullptr);InvalidateRect(item,nullptr,FALSE);
        }
        if(mode==Dragging)move(h,pt);
        if(msg==WM_LBUTTONUP) {
            if(mode==Dragging)finish(h);
            else {
                int row=pressed;
                cancel(h);
                if(row!=desktop.cursor || localView.commits.multiple())desktop.selectCommits(h,row,{},row);
            }
        }
        return true;
    }
    if(panel && msg==WM_MOUSEWHEEL) {
        wheel+=GET_WHEEL_DELTA_WPARAM(w);
        scrollPanel(h,-3*(wheel/WHEEL_DELTA));wheel%=WHEEL_DELTA;
        return true;
    }
    if(msg==WM_TIMER && w==47 && mode==Dragging) {
        if(panel) {
            if(!pulls.repo.empty() && !pulls.current()){cancel(h);return true;}
            if(pulls.poll() && pulls.active){resizePanel(h);move(h,pointer);}
            if(!panel)return true;
            POINT pt=pointer;MapWindowPoints(item,panel,&pt,1);
            int y=pt.y-rowsTop(h),height=visible*rowHeight(h);
            if(y>=0 && y<height && (y<px(h,8) || y>=height-px(h,8)) &&
               (y<px(h,8) || pulls.error.empty() || top+visible<int(targets().size())))
                scrollPanel(h,y<px(h,8)?-1:1);
            return true;
        }
        RECT r{};GetClientRect(item,&r);
        int edge=px(h,16);
        if(pointer.x>=0 && pointer.x<r.right && pointer.y>=-edge && pointer.y<r.bottom+edge) {
            int delta=pointer.y<edge?-1:pointer.y>=r.bottom-edge?1:0;
            if(delta) {
                auto top=int(send(h,ITEMS,LB_GETTOPINDEX));
                send(h,ITEMS,LB_SETTOPINDEX,std::clamp(top+delta,0,int(rows.size())-1));
                if(delta>0)desktop.loadOlder(h,false);
                move(h,pointer);
            }
        }
        return true;
    }
    return false;
}
