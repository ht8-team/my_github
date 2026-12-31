// Keep the selected branch separate from the action: a click only selects a
// destination. Enter or the preview button starts the read-only Git operation.
bool creatingPick(HWND h,const Picker& view) {
    return view.newPick || send(h,PICKER_LIST,LB_GETCOUNT)==0;
}
// Store a stable target index on each row. The optional parent entry is
// shown first and uses one past the end of the actual branch array.
const wchar_t* pickParentTitle(const Json& request) {
    return request.contains("picks")?L"最早所选提交的父提交":L"所选提交的父提交";
}
void drawPickStart(HWND h,const Picker& view,const DRAWITEMSTRUCT& row) {
    if(row.itemID==UINT(-1))return;
    auto dc=row.hDC;
    auto r=row.rcItem;
    auto u=[&](int n){return px(h,n);};
    bool selected=(row.itemState&ODS_SELECTED)!=0;
    bool active=selected && row.hwndItem==GetFocus();
    auto index=size_t(row.itemData);
    if(index>view.entries.size())return;
    bool parent=index==view.entries.size();
    bool here=int(index)==view.current;
    auto title=parent?std::wstring(pickParentTitle(view.request)):view.entries[index];
    auto detail=parent?std::wstring():wide(view.request.at("targets").at(index).value("tip","").substr(0,8));
    if(here)detail=L"当前分支   "+detail;
    auto secondary=active?white:muted;
    fill(dc,r,active?blue:selected?highlight:surface);
    glyph(dc,selected?PICKER_LIST:BRANCH_PICK,u(16),(r.top+r.bottom)/2-u(8),u(16),selected && !active?accent:secondary);
    r.left=u(40);r.right-=u(16);
    if(!detail.empty()) {
        auto width=labelWidth(dc,detail,smallFont);
        label(dc,{r.right-width,r.top,r.right,r.bottom},detail,smallFont,secondary,DT_RIGHT);
        r.right-=width+u(12);
    }
    label(dc,r,title,selected?compactBold:compactFont,active?white:ink);
}
void updatePickDestination(HWND h,const Picker& view) {
    int index=view.selectedRow(h);
    bool valid=size_t(index)<view.entries.size();
    bool creating=creatingPick(h,view);
    bool here=!creating && valid && index==view.current;
    ShowWindow(GetDlgItem(h,PICK_CURRENT),here?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(h,PICK_SWITCH),!here?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(h,PICKER_LIST),creating?SW_HIDE:SW_SHOWNA);
    ShowWindow(GetDlgItem(h,PICK_NEW_TITLE),creating && view.request.value("parents",0)<=1?SW_SHOWNA:SW_HIDE);
    for(int id:{PICK_START_LABEL,PICK_START,INFO})
        ShowWindow(GetDlgItem(h,id),creating?SW_SHOWNA:SW_HIDE);
    set(h,PICKER_ADD,creating?L"返回列表":L"新建分支…");
    ShowWindow(GetDlgItem(h,PICKER_ADD),view.entries.empty()?SW_HIDE:SW_SHOWNA);
    send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)(creating?L"输入新分支名称":L"筛选本地目标分支"));
    if(creating) {
        auto name=readField(h,QUERY);
        const wchar_t* error=nullptr;
        if(name.empty())error=L"请在上方输入新分支名称。";
        else if(!mygh::validBranchName(name) || name=="@" || name.starts_with("refs/"))
            error=L"分支名称无效。请检查空格、连续的点或斜杠。";
        else if(desktop.branchTips.contains(name))error=L"已有同名本地分支，请换一个名称。";
        else if(send(h,PICK_START,LB_GETCURSEL)<0)error=L"请选择新分支的起点。";
        else for(const auto& branch:desktop.branches) {
            const auto& existing=branch.get_ref<const std::string&>();
            auto prefix=std::min(name.size(),existing.size());
            if(name.size()!=existing.size() && name.compare(0,prefix,existing,0,prefix)==0 &&
               (name.size()>prefix?name:existing)[prefix]=='/') {
                error=L"分支路径与已有分支冲突，请换一个名称。";break;
            }
        }
        set(h,PICK_NEW_TITLE,view.newPick || view.entries.empty()?L"新建目标分支":L"没有匹配的分支，可使用上方名称新建");
        set(h,INFO,error?error:L"确认拣选后才创建本地分支，不会自动推送。");
        enabled(h,IDOK,!error);
        set(h,IDOK,L"预览拣选到新分支…");
        return;
    }
    enabled(h,IDOK,valid);
    set(h,IDOK,valid?L"预览拣选到 "+view.entries[index]+L"…":L"预览拣选");
}
INT_PTR CALLBACK destinationProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto view=reinterpret_cast<Picker*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_MEASUREITEM && (w==PICKER_LIST || w==PICK_START)) {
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
        if(view->entries.empty()) {
            RECT r{8,34,217,48};MapDialogRect(h,&r);
            MoveWindow(GetDlgItem(h,QUERY),r.left,r.top,r.right-r.left,r.bottom-r.top,FALSE);
        }
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,PICK_START_LABEL,WM_SETFONT,(WPARAM)compactBold,TRUE);
        send(h,ROUTE_TITLE,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,HEADING,wide(q.value("title","")));
        set(h,ROUTE_TITLE,L"来源  "+wide(q.value("compare",current))+L"    ·    "+wide(q.value("sha","").substr(0,8)));
        if(q.contains("picks")) {
            SetWindowTextW(h,L"选择拣选目标");
            set(h,HEADING,wide(q.value("title",""))+L"    ·    从旧到新");
            set(h,ROUTE_TITLE,L"来源  "+wide(q.value("compare",current))+L"    ·    "+
                wide(q.value("sha","").substr(0,8))+L" → "+wide(q.at("picks").back().get<std::string>().substr(0,8)));
        }
        bool parent=!q.contains("compare") && q.value("parents",0)>0;
        int start=0;
        auto addBase=[&](size_t index,const wchar_t* title) {
            auto row=send(h,PICK_START,LB_ADDSTRING,0,LPARAM(title));
            return row>=0 && send(h,PICK_START,LB_SETITEMDATA,row,index)!=LB_ERR;
        };
        if(parent && !addBase(view->entries.size(),pickParentTitle(q))){EndDialog(h,IDCANCEL);return TRUE;}
        for(int i=0;i<int(view->entries.size());++i) {
            if(!addBase(i,view->entries[i].c_str())){EndDialog(h,IDCANCEL);return TRUE;}
            if(q.at("targets").at(i).at("name")==desktop.displayDefault)start=i+int(parent);
        }
        if(view->current>=0)start=view->current+int(parent);
        for(int id:{QUERY,PICKER_LIST})SetWindowSubclass(GetDlgItem(h,id),pickerKeys,1,0);
        int parents=q.value("parents",0);
        if(parents>1) {
            setParentChoice(h,view->request,1);
            RECT note{8,54,217,68};MapDialogRect(h,&note);
            MoveWindow(GetDlgItem(h,INFO),note.left,note.top,note.right-note.left,note.bottom-note.top,TRUE);
        }
        else {
            ShowWindow(GetDlgItem(h,PICK_BASE_LABEL),SW_HIDE);
            ShowWindow(GetDlgItem(h,PICK_PARENT),SW_HIDE);
            RECT r{0,53,225,161};
            MapDialogRect(h,&r);
            MoveWindow(GetDlgItem(h,PICKER_LIST),r.left,r.top,r.right-r.left,r.bottom-r.top,TRUE);
        }
        // The branch picker shares vertical space with the start list.
        // Only shrink the whole window when there is no other pane.
        if(view->entries.empty())fitDialogRows(h,PICK_START,1);
        else {
            auto list=GetDlgItem(h,PICK_START);
            RECT r{};GetClientRect(list,&r);
            int height=int(send(h,PICK_START,LB_GETITEMHEIGHT));
            if(height>0 && r.bottom>=height) {
                int slots=r.bottom/height;
                height=r.bottom/slots;
                send(h,PICK_START,LB_SETITEMHEIGHT,0,height);
                RECT frame{};GetWindowRect(list,&frame);
                SetWindowPos(list,nullptr,0,0,frame.right-frame.left,frame.bottom-frame.top-r.bottom+slots*height,
                    SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            }
        }
        send(h,PICK_START,LB_SETCURSEL,start);
        CheckDlgButton(h,PICK_SWITCH,view->switchAfterPick?BST_CHECKED:BST_UNCHECKED);
        view->filter(h);updatePickDestination(h,*view);
        SetFocus(GetDlgItem(h,QUERY));return FALSE;
    }
    if(!view)return FALSE;
    if(msg==WM_DRAWITEM) {
        if(w==PICK_START){drawPickStart(h,*view,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
        if(w!=PICKER_LIST)return repositoryDivider(w,l);
        view->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    auto id=LOWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(id==PICK_PARENT){chooseParent(h,view->request);return TRUE;}
    if(id==PICKER_ADD) {
        view->newPick=!creatingPick(h,*view);
        if(!view->newPick && send(h,PICKER_LIST,LB_GETCOUNT)==0)set(h,QUERY,L"");
        updatePickDestination(h,*view);
        SetFocus(GetDlgItem(h,QUERY));send(h,QUERY,EM_SETSEL,0,-1);return TRUE;
    }
    if(id==PICK_START && HIWORD(w)==LBN_SELCHANGE){updatePickDestination(h,*view);return TRUE;}
    if(id==QUERY && HIWORD(w)==EN_CHANGE) {
        view->filter(h);updatePickDestination(h,*view);return TRUE;
    }
    if(id==PICKER_LIST && HIWORD(w)==LBN_SELCHANGE){updatePickDestination(h,*view);return TRUE;}
    if(id!=IDOK)return FALSE;
    auto& q=view->request;
    auto index=view->selectedRow(h);
    if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
    if(q.value("parents",0)>1 && !q.contains("mainline"))return TRUE;
    if(creatingPick(h,*view)) {
        auto row=send(h,PICK_START,LB_GETCURSEL);
        if(row<0)return TRUE;
        auto base=send(h,PICK_START,LB_GETITEMDATA,row);
        if(base<0 || size_t(base)>q.at("targets").size())return TRUE;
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
bool pickDestination(HWND h,Json& q,bool create,bool switchAfter) {
    Picker view{LOG_PICK};
    view.newPick=create;view.switchAfterPick=switchAfter;
    view.request=std::move(q);
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(PICK_COMMIT_DIALOG),h,destinationProc,(LPARAM)&view)!=IDOK)return false;
    q=std::move(view.request);
    return true;
}
