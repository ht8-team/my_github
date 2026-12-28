// Keep the selected branch separate from the action: a click only selects a
// destination. Enter or the preview button starts the read-only Git operation.
void updatePickDestination(HWND h,const Picker& view) {
    int index=view.selectedRow(h);
    bool valid=size_t(index)<view.entries.size();
    bool here=valid && index==view.current;
    ShowWindow(GetDlgItem(h,PICK_CURRENT),here?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(h,PICK_SWITCH),valid && !here?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(h,INFO),valid?SW_HIDE:SW_SHOWNA);
    ShowWindow(GetDlgItem(h,PICKER_LIST),valid?SW_SHOWNA:SW_HIDE);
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
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"筛选本地目标分支");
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
    if(id==QUERY && HIWORD(w)==EN_CHANGE) {
        view->filter(h);updatePickDestination(h,*view);return TRUE;
    }
    if(id==PICKER_LIST && HIWORD(w)==LBN_SELCHANGE){updatePickDestination(h,*view);return TRUE;}
    if(id!=IDOK)return FALSE;
    auto& q=view->request;
    auto index=view->selectedRow(h);
    if(size_t(index)>=q.at("targets").size() || !IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
    if(q.value("parents",0)>1) {
        int parent=int(send(h,PICK_PARENT,CB_GETCURSEL));
        if(parent<0)return TRUE;
        q["mainline"]=parent+1;
    }
    auto& target=q.at("targets").at(index);
    q["target"]=target.at("name");q["targetHead"]=target.at("tip");
    q["switch"]=index!=view->current && IsDlgButtonChecked(h,PICK_SWITCH)==BST_CHECKED;
    EndDialog(h,IDOK);return TRUE;
}
bool pickDestination(HWND h,Json& q) {
    Picker view{LOG_PICK};
    view.request=std::move(q);
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(PICK_COMMIT_DIALOG),h,destinationProc,(LPARAM)&view)!=IDOK)return false;
    q=std::move(view.request);
    return true;
}
