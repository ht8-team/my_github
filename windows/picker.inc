struct Picker {
    int anchor;
    std::vector<std::wstring> entries;
    int current=-1,choice=-1;
    bool hasRemote=false,merge=false,squash=false,deleting=false;
    std::vector<std::string> sources;
    size_t localCount=0;
    int requested=-1,running=-1;
    ULONGLONG due=0;
    std::future<LocalResult> task;
    Json request,plan;
    int selectedRow(HWND h) const {
        auto pos=send(h,PICKER_LIST,LB_GETCURSEL);
        return pos<0?-1:int(send(h,PICKER_LIST,LB_GETITEMDATA,pos));
    }
    void selectSource(HWND h) {
        if(!merge)return;
        requested=selectedRow(h);
        due=GetTickCount64()+140;
        plan=nullptr;
        enabled(h,IDOK,false);set(h,IDOK,L"继续");
        set(h,INFO,requested<0?L"没有匹配的分支":L"正在检查提交与冲突…");
    }
    void preview(HWND h) {
        if(task.valid()) {
            if(task.wait_for(0s)!=std::future_status::ready)return;
            auto result=task.get();
            if(running==requested && requested==selectedRow(h)) {
                plan=std::move(result.data);
                if(!plan.value("ok",false)){set(h,INFO,wide(plan.value("error","无法预览合并")));return;}
                if(plan.value("mode","")=="current"){set(h,INFO,L"当前分支已包含该来源的全部提交。");return;}
                auto count=std::to_wstring(plan.value("commits",0));
                size_t conflicts=plan.at("conflicts").size();
                auto summary=L"来源有 "+count+L" 个新提交。";
                if(conflicts)summary+=L"需要处理 "+std::to_wstring(conflicts)+L" 个文件冲突。";
                else if(plan.at("mode")=="fastForward")summary+=L"可直接快进，无需创建合并提交。";
                else summary+=squash?L"未发现冲突，可压缩为一个提交。":L"未发现冲突，可自动合并。";
                set(h,INFO,summary);
                set(h,IDOK,conflicts?L"处理冲突…":L"核对合并…");enabled(h,IDOK,true);
            }
        }
        if(plan.is_object() || requested<0 || size_t(requested)>=sources.size() || GetTickCount64()<due)return;
        running=requested;
        request={{"op","mergePreview"},{"target",sources.at(running)},{"remote",size_t(running)>=localCount},
            {"squash",squash},{"version",desktop.version},{"author",desktop.author},{"email",desktop.email}};
        task=std::async(std::launch::async,[folder=desktop.path,q=request]{return LocalResult{mygh::local(folder,q),{}};});
    }
    void filter(HWND h) {
        auto term=text(h,QUERY);
        send(h,PICKER_LIST,LB_RESETCONTENT);
        int size=0;
        for(int i=0;i<int(entries.size());++i) {
            if(!term.empty() && FindNLSStringEx(LOCALE_NAME_USER_DEFAULT,FIND_FROMSTART|NORM_IGNORECASE,
                entries[i].c_str(),-1,term.c_str(),-1,nullptr,nullptr,nullptr,0)<0)continue;
            auto pos=send(h,PICKER_LIST,LB_ADDSTRING,0,(LPARAM)entries[i].c_str());
            if(pos>=0){send(h,PICKER_LIST,LB_SETITEMDATA,pos,i);++size;}
        }
        if(size)send(h,PICKER_LIST,LB_SETCURSEL,0);
        set(h,INFO,size?((anchor==REPOSITORY || anchor==RECENT_LOCAL)?L"最近打开的仓库":hasRemote?L"本地分支与 origin 跟踪分支":L"本地分支"):L"没有匹配项");
        if(merge){selectSource(h);return;}
        if(size && deleting)set(h,INFO,L"选择要删除的分支，仅允许删除已合入的分支");
        enabled(h,IDOK,size>0);
    }
};
LRESULT CALLBACK pickerKeys(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    auto dialog=GetParent(item);
    bool search=GetDlgCtrlID(item)==QUERY;
    if(search && msg==WM_GETDLGCODE && (w==VK_DOWN || w==VK_UP))
        return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
    if(search && msg==WM_KEYDOWN && (w==VK_DOWN || w==VK_UP)) {
        auto count=send(dialog,PICKER_LIST,LB_GETCOUNT);
        if(count>0) {
            int current=int(send(dialog,PICKER_LIST,LB_GETCURSEL));
            send(dialog,PICKER_LIST,LB_SETCURSEL,std::clamp(current+(w==VK_DOWN?1:-1),0,int(count)-1));
            SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(PICKER_LIST,LBN_SELCHANGE),(LPARAM)GetDlgItem(dialog,PICKER_LIST));
        }
        return 0;
    }
    auto result=DefSubclassProc(item,msg,w,l);
    if(!search && msg==WM_LBUTTONUP && !GetDlgItem(dialog,HEADING)) {
        auto hit=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
        if(!HIWORD(hit) && LOWORD(hit)==send(dialog,PICKER_LIST,LB_GETCURSEL))
            PostMessageW(dialog,WM_COMMAND,IDOK,0);
    }
    return result;
}
INT_PTR CALLBACK pickerProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto state=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        state=reinterpret_cast<Picker*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        RECT at{},r{};
        GetWindowRect(GetDlgItem(GetParent(h),state->anchor),&at);GetWindowRect(h,&r);
        MONITORINFO monitor{sizeof monitor};
        GetMonitorInfoW(MonitorFromRect(&at,MONITOR_DEFAULTTONEAREST),&monitor);
        int y=std::min(at.bottom,monitor.rcWork.bottom-(r.bottom-r.top));
        auto x=std::clamp(at.left,monitor.rcWork.left,std::max(monitor.rcWork.left,monitor.rcWork.right-(r.right-r.left)));
        if(!state->merge)SetWindowPos(h,nullptr,x,std::max<int>(monitor.rcWork.top,y),0,0,SWP_NOSIZE|SWP_NOZORDER);
        bool repo=(state->anchor==REPOSITORY || state->anchor==RECENT_LOCAL),compare=state->anchor==LOG_COMPARE;
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)(repo?L"筛选仓库":L"筛选分支"));
        send(h,PICKER_LIST,LB_SETITEMHEIGHT,0,px(h,repo?44:29));
        if(state->merge) {
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            set(h,HEADING,(state->squash?L"压缩合并到  ":L"合并到  ")+wide(desktop.version.value("branch","")));
            if(!SetTimer(h,1,50,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        } else {
            set(h,PICKER_ADD,state->deleting?L"取消":repo?L"添加本地仓库…":compare?L"结束比较":L"新建分支…");
            set(h,IDOK,state->deleting?L"核对删除…":repo?L"打开":compare?L"比较":L"切换");
        }
        for(int id:{QUERY,PICKER_LIST})SetWindowSubclass(GetDlgItem(h,id),pickerKeys,1,0);
        state->filter(h);return TRUE;
    }
    if(!state)return FALSE;
    if(msg==WM_TIMER && state->merge){state->preview(h);return TRUE;}
    if(msg==WM_DRAWITEM) {
        auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        if(d.CtlID!=PICKER_LIST || d.itemID==UINT(-1) || d.itemData>=state->entries.size())return TRUE;
        auto r=d.rcItem;
        bool hit=(d.itemState&ODS_SELECTED)!=0,repo=(state->anchor==REPOSITORY || state->anchor==RECENT_LOCAL);
        fill(d.hDC,r,hit?blue:surface);
        auto& value=state->entries[d.itemData];
        int mid=(r.top+r.bottom)/2;
        glyph(d.hDC,repo?REPOSITORY:BRANCH_PICK,px(h,9),mid-px(h,8),px(h,16),hit?white:muted);
        r.left=px(h,34);r.right-=px(h,30);
        auto title=value;
        if(repo) {
            title=value.substr(value.find_last_of(L"\\/")+1);
            label(d.hDC,{r.left,mid,r.right,r.bottom},value,smallFont,hit?white:muted);
            r.bottom=mid;
        }
        label(d.hDC,r,title,compactBold,hit?white:ink);
        if(int(d.itemData)==state->current)label(d.hDC,{r.right,r.top,d.rcItem.right,r.bottom},L"✓",bodyFont,hit?white:accent,DT_CENTER);
        return TRUE;
    }
    if(msg==WM_ACTIVATE && !state->merge && LOWORD(w)==WA_INACTIVE && IsWindowVisible(h)){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==QUERY && HIWORD(w)==EN_CHANGE){state->filter(h);return TRUE;}
    if(id==PICKER_LIST && HIWORD(w)==LBN_SELCHANGE){state->selectSource(h);return TRUE;}
    if(id==IDCANCEL || id==PICKER_ADD){EndDialog(h,id);return TRUE;}
    if(id==IDOK) {
        if(state->merge && (!IsWindowEnabled(GetDlgItem(h,IDOK)) || state->selectedRow(h)!=state->running))return TRUE;
        int index=int(send(h,PICKER_LIST,LB_GETCURSEL));
        if(index>=0) {
            state->choice=int(send(h,PICKER_LIST,LB_GETITEMDATA,index));
            EndDialog(h,IDOK);
        }
        return TRUE;
    }
    return FALSE;
}
void createBranch(HWND h,bool rename=false) {
    auto current=desktop.version.value("branch","");
    if(!desktop.branchTips.contains(current)){set(h,STATUS,L"请先在本地分支上完成首次提交");return;}
    if(rename && !localView.stashes.empty()){set(h,STATUS,L"请先处理当前分支的搁置记录，再进行重命名");return;}
    BranchForm form{rename,current};
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(BRANCH_DIALOG),h,branchProc,(LPARAM)&form)==IDOK)
        desktop.start(h,{{"op",rename?"renameBranch":"createBranch"},{"version",desktop.version},{"target",form.name},{"confirmed",true}});
}
void chooseBranchToDelete(HWND h) {
    Picker picker{BRANCH_PICK};
    picker.deleting=true;
    std::vector<std::string> names;
    auto current=desktop.version.value("branch","");
    for(const auto& branch:desktop.branches) {
        auto name=branch.get<std::string>();
        if(name==current || name=="main" || name=="master" || name==desktop.defaultBranch ||
           !desktop.branchTips.contains(name))continue;
        names.push_back(name);picker.entries.push_back(wide(name));
    }
    if(names.empty()){set(h,STATUS,L"没有其他可删除的本地分支");return;}
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker)!=IDOK ||
       picker.choice<0 || size_t(picker.choice)>=names.size())return;
    auto& target=names.at(picker.choice);
    auto tip=desktop.branchTips.at(target).get<std::string>();
    auto message=L"删除本地分支 "+wide(target)+L"？\n\n分支提交    "+wide(tip)+
        L"\n当前分支    "+wide(current)+L"\n\n仅在当前分支已包含全部提交时删除。远程分支不受影响。此操作无法在应用中撤销。";
    if(MessageBoxW(h,message.c_str(),L"确认删除本地分支",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES)
        desktop.start(h,{{"op","deleteBranch"},{"version",desktop.version},{"target",target},{"targetHead",tip},{"confirmed",true}});
}
void pickLocal(HWND h,int id) {
    Picker picker{id};
    if(id==REPOSITORY || id==RECENT_LOCAL) {
        for(auto& folder:recentPaths) {
            if(folder==desktop.path && localMode)picker.current=int(picker.entries.size());
            picker.entries.push_back(wide(folder));
        }
    } else for(auto& branch:desktop.branches) {
        if(branch==desktop.version.at("branch"))picker.current=int(picker.entries.size());
        picker.entries.push_back(wide(branch.get<std::string>()));
    }
    if(id==BRANCH_PICK && !desktop.remoteBranches.empty()) {
        picker.hasRemote=true;
        for(auto& branch:desktop.remoteBranches)
            picker.entries.push_back(L"origin/"+wide(branch.value("name","")));
    }
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker);
    if(answer!=IDOK && answer!=PICKER_ADD)return;
    bool add=answer==PICKER_ADD;
    if(id==REPOSITORY || id==RECENT_LOCAL) {
        if(add)desktop.open(h);
        else if(picker.choice!=picker.current)desktop.open(h,recentPaths.at(picker.choice));
    } else if(id==LOG_COMPARE) {
        localView.compare=add?"":desktop.branches.at(picker.choice).get<std::string>();
        desktop.command(h,LOCAL_HISTORY,0);
    } else if(add)createBranch(h);
    else if(size_t(picker.choice)>=desktop.branches.size()) {
        auto& item=desktop.remoteBranches.at(size_t(picker.choice)-desktop.branches.size());
        desktop.start(h,{{"op","checkout"},{"version",desktop.version},{"target",item.at("name")},{"remoteTip",item.at("tip")}});
    } else if(picker.choice!=picker.current)
        desktop.start(h,{{"op","checkout"},{"version",desktop.version},{"target",desktop.branches.at(picker.choice)}});
}
void chooseMerge(HWND h,int id) {
    if(desktop.task.valid() || !localMode)return;
    bool squash=id==BRANCH_SQUASH;
    auto current=desktop.version.value("branch","");
    std::string target="origin/"+current;
    bool remote=id==MERGE_ORIGIN;
    if(!remote) {
        Picker picker{BRANCH_PICK};
        picker.merge=true;picker.squash=squash;
        for(const auto& local:desktop.branches) {
            auto name=local.get<std::string>();
            if(name==current)continue;
            picker.sources.push_back(name);picker.entries.push_back(wide(name));
        }
        picker.localCount=picker.sources.size();
        for(const auto& other:desktop.trackingNames) {
            auto name=other.get<std::string>();
            picker.sources.push_back(name);picker.entries.push_back(wide(name)+L"   ·   远程");
        }
        if(picker.sources.empty()){set(h,STATUS,L"暂无可合并的分支，请先抓取或创建分支");return;}
        auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(MERGE_PICK_DIALOG),h,pickerProc,(LPARAM)&picker);
        if(picker.task.valid()) {
            // Let the existing worker finish without blocking Escape or starting a second Git operation.
            desktop.operation="discardPreview";desktop.task=std::move(picker.task);desktop.controls(h);return;
        }
        if(answer!=IDOK || picker.choice<0 || picker.choice!=picker.running || !picker.plan.value("ok",false))return;
        if(confirmMerge(h,picker.request,picker.plan))desktop.start(h,std::move(picker.request));
        else set(h,STATUS,L"已取消合并，工作区没有改动");
        return;
    }
    desktop.start(h,{{"op","mergePreview"},{"target",target},{"remote",remote},{"squash",squash},
        {"version",desktop.version},{"author",desktop.author},{"email",desktop.email}});
}
