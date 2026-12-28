// Keep the selected branch separate from the action: a click only selects a
// destination. Enter or the preview button starts the read-only Git operation.
bool creatingPick(HWND h,const Picker& view) {
    return view.newPick || send(h,PICKER_LIST,LB_GETCOUNT)==0;
}
void updatePickDestination(HWND h,const Picker& view) {
    int index=view.selectedRow(h);
    bool valid=size_t(index)<view.entries.size();
    bool creating=creatingPick(h,view);
    bool here=!creating && valid && index==view.current;
    ShowWindow(GetDlgItem(h,PICK_CURRENT),here?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(h,PICK_SWITCH),!here?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(h,PICKER_LIST),creating?SW_HIDE:SW_SHOWNA);
    for(int id:{PICK_NEW_TITLE,PICK_START_LABEL,PICK_START,INFO})
        ShowWindow(GetDlgItem(h,id),creating?SW_SHOWNA:SW_HIDE);
    set(h,PICKER_ADD,creating?L"返回列表":L"新建分支…");
    enabled(h,PICKER_ADD,!view.entries.empty());
    send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)(creating?L"输入新分支名称":L"筛选本地目标分支"));
    if(creating) {
        auto name=readField(h,QUERY);
        const wchar_t* error=nullptr;
        if(name.empty())error=L"请在上方输入新分支名称。";
        else if(!mygh::validBranchName(name) || name=="@" || name.starts_with("refs/"))
            error=L"分支名称无效。请检查空格、连续的点或斜杠。";
        else if(desktop.branchTips.contains(name))error=L"已有同名本地分支，请换一个名称。";
        else if(send(h,PICK_START,CB_GETCURSEL)<0)error=L"请选择新分支的起点。";
        set(h,PICK_NEW_TITLE,view.newPick || view.entries.empty()?L"新建目标分支":L"没有匹配的分支，可使用上方名称新建");
        set(h,INFO,error?error:L"先预览这次提交的改动。确认后才创建本地分支，不会推送。");
        enabled(h,IDOK,!error);
        set(h,IDOK,L"预览拣选到新分支…");
        return;
    }
    enabled(h,IDOK,valid);
    set(h,IDOK,valid?L"预览拣选到 "+view.entries[index]+L"…":L"预览拣选");
}
INT_PTR CALLBACK destinationProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto view=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_MEASUREITEM && w==PICKER_LIST) {
        reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,30);
        return TRUE;
    }
    if(msg==WM_INITDIALOG) {
        view=reinterpret_cast<Picker*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        const auto& q=view->request;
        auto current=q.at("version").value("branch","");
        for(const auto& target:q.at("targets")) {
            if(target.at("name")==current)view->current=int(view->entries.size());
            view->entries.push_back(wide(target.value("name","")));
        }
        view->localCount=view->entries.size();
        view->prepare();
        if(view->current>=0)view->items[view->current].description=L"当前分支";
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,wide(q.value("title","")));
        set(h,ROUTE_TITLE,L"来源  "+wide(q.value("compare",current))+L"    ·    "+wide(q.value("sha","").substr(0,8)));
        int start=0;
        for(int i=0;i<int(view->entries.size());++i) {
            const auto& title=view->entries[i];
            send(h,PICK_START,CB_ADDSTRING,0,(LPARAM)title.c_str());
            if(q.at("targets").at(i).at("name")==desktop.displayDefault)start=i;
        }
        if(view->current>=0)start=view->current;
        if(!q.contains("compare") && q.value("parents",0)>0)
            send(h,PICK_START,CB_ADDSTRING,0,(LPARAM)L"所选提交的父提交");
        send(h,PICK_START,CB_SETCURSEL,start);
        send(h,PICK_START,CB_SETDROPPEDWIDTH,px(h,365));
        for(int id:{QUERY,PICKER_LIST})SetWindowSubclass(GetDlgItem(h,id),pickerKeys,1,0);
        int parents=q.value("parents",0);
        if(parents>1)parentChoices(h,parents);
        else {
            ShowWindow(GetDlgItem(h,PICK_BASE_LABEL),SW_HIDE);
            ShowWindow(GetDlgItem(h,PICK_PARENT),SW_HIDE);
            RECT r{10,52,240,153};
            MapDialogRect(h,&r);
            MoveWindow(GetDlgItem(h,PICKER_LIST),r.left,r.top,r.right-r.left,r.bottom-r.top,TRUE);
        }
        CheckDlgButton(h,PICK_SWITCH,BST_CHECKED);
        view->filter(h);updatePickDestination(h,*view);
        SetFocus(GetDlgItem(h,QUERY));return FALSE;
    }
    if(!view)return FALSE;
    if(msg==WM_DRAWITEM) {
        if(w!=PICKER_LIST)return repositoryDivider(w,l);
        view->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    auto id=LOWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(id==PICKER_ADD) {
        view->newPick=!creatingPick(h,*view);
        if(!view->newPick && send(h,PICKER_LIST,LB_GETCOUNT)==0)set(h,QUERY,L"");
        updatePickDestination(h,*view);
        SetFocus(GetDlgItem(h,QUERY));send(h,QUERY,EM_SETSEL,0,-1);return TRUE;
    }
    if(id==PICK_START && HIWORD(w)==CBN_SELCHANGE){updatePickDestination(h,*view);return TRUE;}
    if(id==QUERY && HIWORD(w)==EN_CHANGE) {
        view->filter(h);updatePickDestination(h,*view);return TRUE;
    }
    if(id==PICKER_LIST && HIWORD(w)==LBN_SELCHANGE){updatePickDestination(h,*view);return TRUE;}
    if(id!=IDOK)return FALSE;
    auto& q=view->request;
    auto index=view->selectedRow(h);
    if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
    if(q.value("parents",0)>1) {
        int parent=int(send(h,PICK_PARENT,CB_GETCURSEL));
        if(parent<0)return TRUE;
        q["mainline"]=parent+1;
    }
    if(creatingPick(h,*view)) {
        int base=int(send(h,PICK_START,CB_GETCURSEL));
        if(base<0)return TRUE;
        q["target"]=readField(h,QUERY);
        if(size_t(base)<q.at("targets").size()) {
            const auto& start=q.at("targets").at(base);
            q["createBase"]=start.at("name");q["targetHead"]=start.at("tip");
        } else q["createBase"]="";
        q["switch"]=IsDlgButtonChecked(h,PICK_SWITCH)==BST_CHECKED;
    } else {
        if(size_t(index)>=q.at("targets").size())return TRUE;
        auto& target=q.at("targets").at(index);
        q["target"]=target.at("name");q["targetHead"]=target.at("tip");
        q["switch"]=index!=view->current && IsDlgButtonChecked(h,PICK_SWITCH)==BST_CHECKED;
    }
    EndDialog(h,IDOK);return TRUE;
}
bool pickDestination(HWND h,Json& q) {
    Picker view{LOG_PICK};
    view.request=std::move(q);
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(PICK_COMMIT_DIALOG),h,destinationProc,(LPARAM)&view)!=IDOK)return false;
    q=std::move(view.request);
    return true;
}
