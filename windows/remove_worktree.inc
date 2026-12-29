bool canRemoveTree(const Json& row) {
    return row.is_object() && (row.contains("identity") || row.contains("missingTree")) &&
        !row.value("main",true) && !row.value("locked",true) && !localView.merging() && localView.amendSha.empty();
}
std::string treeCommon() {
    for(const auto& row:localView.worktrees)
        if(row.value("current",false) && row.contains("identity"))return row.at("identity").value("common","");
    return {};
}
bool hasTreeArchives() {
    auto common=treeCommon();
    return !common.empty() && std::any_of(repoLibrary.removedTrees.begin(),repoLibrary.removedTrees.end(),
        [&](const Json& item){return item.at("receipt").at("tree").value("common","")==common;});
}
// Retain the standard combo's keyboard navigation, popup and accessibility.
LRESULT CALLBACK archiveChoice(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(msg!=WM_PAINT && msg!=WM_PRINTCLIENT && msg!=WM_PRINT) {
        auto result=DefSubclassProc(item,msg,w,l);
        if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==CB_SETCURSEL || msg==WM_ENABLE)
            InvalidateRect(item,nullptr,FALSE);
        return result;
    }
    PAINTSTRUCT paint{};
    HDC dc=msg==WM_PAINT?BeginPaint(item,&paint):HDC(w);
    auto save=SaveDC(dc);
    RECT r{};GetClientRect(item,&r);fill(dc,r,surface);
    auto u=[&](int n){return px(item,n);};
    RECT frame=r;InflateRect(&frame,-1,-1);
    inputFrame(item,dc,frame,GetFocus()==item);
    auto fg=IsWindowEnabled(item)?ink:muted;
    int x=r.right-u(16),y=r.bottom/2;
    r.left+=u(9);r.right-=u(32);
    label(dc,r,text(GetParent(item),TREE_ARCHIVES),bodyFont,fg);
    auto pen=SelectObject(dc,GetStockObject(DC_PEN));
    SetDCPenColor(dc,fg);
    MoveToEx(dc,x-u(4),y-u(2),nullptr);LineTo(dc,x,y+u(2));LineTo(dc,x+u(4),y-u(2));
    SelectObject(dc,pen);RestoreDC(dc,save);
    if(msg==WM_PAINT)EndPaint(item,&paint);
    return 0;
}
struct ArchiveTreeForm : WorktreeForm {
    Json row,checkout;
    std::vector<Json> choices;
    std::string owner=recentOwner(),registered;
    bool restore=false,dirty=false;
    void preview(HWND h) {
        enabled(h,IDOK,false);
        dirty=false;CheckDlgButton(h,TREE_INCLUDE,BST_UNCHECKED);ShowWindow(GetDlgItem(h,TREE_INCLUDE),SW_HIDE);
        request={{"version",version},{"op",restore?"restoreWorktree":"removeWorktree"}};
        if(restore) {
            auto pos=send(h,TREE_ARCHIVES,CB_GETCURSEL);
            if(size_t(pos)>=choices.size())return;
            auto& item=choices.at(pos);
            registered=item.value("path","");
            request["receipt"]=item.at("receipt");
            row=item.at("receipt").at("tree");
            set(h,REPO_LOCATION,wide(row.value("path","")));
            InvalidateRect(GetDlgItem(h,TREE_ARCHIVES),nullptr,FALSE);
            set(h,IDOK,row.value("missingOnly",false)?L"恢复记录":L"恢复工作树");
        } else {
            request["tree"]=row.at(row.contains("identity")?"identity":"missingTree");
            registered=registeredTreePath(row);
            set(h,REPO_LOCATION,wide(row.value("path","")));
            set(h,REPO_GUIDE,folderName(row.value("path","")));
            if(checkout.is_object()) {
                request["checkoutBranch"]=checkout.at("target");
                request["checkoutTip"]=checkout.at("expectedTip");
                set(h,IDOK,L"移除并切换");
            } else if(row.contains("missingTree"))set(h,IDOK,L"移除记录");
        }
        set(h,TREE_STATE,L"");message(h,L"正在核对工作树和分支…");
        enabled(h,TREE_ARCHIVES,false);task=readLocalAsync(folder,request);
    }
    void ready(HWND h) {
        if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return;
        auto result=task.get().data;
        if(writing && result.value("ok",false)){created=std::move(result);EndDialog(h,IDOK);return;}
        if(writing && !restore) {
            auto& receipt=request.at("plan").at("receipt");
            editLibrary(h,[&](auto& list){list.finishRemoval(receipt,false,true);});
        }
        writing=false;
        enabled(h,TREE_ARCHIVES,true);enabled(h,LIB_REVEAL,true);enabled(h,IDCANCEL,true);
        if(!result.contains("plan")) {
            request=nullptr;enabled(h,IDOK,false);ShowWindow(GetDlgItem(h,TREE_INCLUDE),SW_HIDE);
            message(h,wide(result.value("error","工作树已变化，请刷新列表")),true);return;
        }
        request["plan"]=result.at("plan");
        const auto& receipt=request.at("plan").at("receipt");
        const auto& state=receipt.at("state");
        auto branch=state.value("branch","");
        auto label=branch.empty()?std::wstring(L"分离 HEAD"):wide(branch);
        label+=L"    ·    "+wide(state.value("head","").substr(0,8));
        bool missing=receipt.at("tree").value("missingOnly",false);
        if(missing)label+=L"    ·    目录缺失";
        else {
            const auto& data=receipt.at("details");
            dirty=!restore && data.value("dirty",false);
            if(data.value("dirty",false))label+=L"    ·    改动 "+displayCount(data.value("tracked",0))+
                L"    未跟踪 "+displayCount(data.value("untracked",0))+L"    忽略 "+displayCount(data.value("ignored",0));
            else label+=L"    ·    工作区干净";
        }
        set(h,TREE_STATE,label);
        if(restore)message(h,missing?L"仅恢复 Git 登记记录。原目录仍然缺失，不会重建文件。":
            L"将文件和 Git 记录移回原位置。不会覆盖现有目录，也不会自动切换工作树。");
        else if(checkout.is_object())message(h,L"移除登记后将在当前目录切换到该分支。若目录已搬走，请取消并先修复工作树。\r\n之后取消切换不会撤销移除，可从「仓库」菜单恢复记录。");
        else if(missing)message(h,L"原目录不存在。只将登记记录移入本机恢复目录，保留分支。请先确认目录没有被移走。");
        else message(h,std::wstring(row.value("current",false)?L"移除后将切回主工作树。":L"当前工作树保持打开。")+
            L"本地分支保留。文件移到本机恢复目录后仍占用磁盘空间。\r\n可从「仓库」菜单恢复。");
        if(dirty)ShowWindow(GetDlgItem(h,TREE_INCLUDE),SW_SHOWNA);
        enabled(h,IDOK,!dirty);
    }
    void submit(HWND h) {
        if(task.valid() || writing || !request.contains("plan") || !IsWindowEnabled(GetDlgItem(h,IDOK)))return;
        if(owner!=recentOwner() || desktop.task.valid() || desktop.path!=folder || version!=desktop.version ||
           localView.merging() || !localView.amendSha.empty()) {
            message(h,L"当前账号或仓库已变化，请刷新工作树列表。",true);enabled(h,IDOK,false);return;
        }
        auto& receipt=request.at("plan").at("receipt");
        if(!restore && !editLibrary(h,[&](auto& list){list.prepareRemoval(registered,receipt);})) {
            message(h,L"无法保存本机恢复记录，已取消移除。",true);return;
        }
        request["includeChanges"]=IsDlgButtonChecked(h,TREE_INCLUDE)==BST_CHECKED;
        request["confirmed"]=true;writing=true;
        for(int id:{TREE_INCLUDE,TREE_ARCHIVES,LIB_REVEAL,IDCANCEL,IDOK})enabled(h,id,false);
        message(h,restore?L"正在恢复工作树…":L"正在移入恢复目录…");
        task=readLocalAsync(folder,request);
    }
};
INT_PTR CALLBACK archiveTreeProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<ArchiveTreeForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<ArchiveTreeForm*>(l);
        styleDialog(h);SetWindowSubclass(h,WorktreeForm::colors,3,DWORD_PTR(static_cast<WorktreeForm*>(form)));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{REPO_LOCATION,TREE_STATE,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        if(form->restore || form->row.contains("missingTree")) {
            RECT gap{0,0,0,24};MapDialogRect(h,&gap);
            for(auto id:{REPO_DIVIDER,LIB_REVEAL,IDCANCEL,IDOK}) {
                auto item=GetDlgItem(h,id);
                RECT rect{};GetWindowRect(item,&rect);MapWindowPoints(nullptr,h,(POINT*)&rect,2);
                SetWindowPos(item,nullptr,rect.left,rect.top-gap.bottom,0,0,SWP_NOSIZE|SWP_NOZORDER);
            }
            RECT frame{};GetWindowRect(h,&frame);
            SetWindowPos(h,nullptr,0,0,frame.right-frame.left,frame.bottom-frame.top-gap.bottom,SWP_NOMOVE|SWP_NOZORDER);
        }
        if(form->restore) {
            SetWindowSubclass(GetDlgItem(h,TREE_ARCHIVES),archiveChoice,4,0);
            send(h,TREE_ARCHIVES,CB_SETITEMHEIGHT,WPARAM(-1),px(h,26));
            ShowWindow(GetDlgItem(h,LIB_REVEAL),SW_SHOWNA);
            SetWindowTextW(h,L"恢复工作树");set(h,HEADING,L"恢复已移除的工作树");
            ShowWindow(GetDlgItem(h,REPO_GUIDE),SW_HIDE);ShowWindow(GetDlgItem(h,TREE_ARCHIVES),SW_SHOWNA);
            for(const auto& item:form->choices) {
                auto& receipt=item.at("receipt");
                auto label=folderName(receipt.at("tree").value("path",""))+L"    ·    "+wide(receipt.at("state").value("head","").substr(0,8));
                if(send(h,TREE_ARCHIVES,CB_ADDSTRING,0,(LPARAM)label.c_str())<0){EndDialog(h,IDCANCEL);return TRUE;}
            }
            send(h,TREE_ARCHIVES,CB_SETCURSEL,0);
        } else if(form->checkout.is_object()) {
            SetWindowTextW(h,L"切换分支");
            set(h,HEADING,L"分支所在的工作树已缺失");
        } else if(form->row.contains("missingTree"))set(h,HEADING,L"移除缺失的工作树记录");
        SetWindowLongPtrW(h,DWLP_USER,l);
        if(!SetTimer(h,1,40,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        form->preview(h);SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM)return worktreeFormProc(h,msg,w,l);
    if(msg==WM_TIMER && w==1){form->ready(h);return TRUE;}
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
        if(!form->writing)EndDialog(h,IDCANCEL);
        return TRUE;
    }
    if(msg!=WM_COMMAND || form->writing)return FALSE;
    if(LOWORD(w)==LIB_REVEAL && form->restore) {
        auto pos=send(h,TREE_ARCHIVES,CB_GETCURSEL);
        if(size_t(pos)>=form->choices.size())return TRUE;
        auto id=form->choices.at(pos).at("receipt").value("id","");
        if(id.empty() || id.find_first_not_of("0123456789-")!=id.npos)return TRUE;
        auto path=std::filesystem::u8path(treeCommon())/L"mygithub-removed"/std::filesystem::u8path(id);
        std::error_code ec;
        if(!std::filesystem::is_directory(path,ec) ||
           (INT_PTR)ShellExecuteW(h,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32)
            form->message(h,L"无法打开恢复目录，请核对仓库位置。",true);
        return TRUE;
    }
    if(LOWORD(w)==TREE_ARCHIVES && HIWORD(w)==CBN_SELCHANGE && !form->task.valid()){form->preview(h);return TRUE;}
    if(LOWORD(w)==TREE_INCLUDE && form->dirty && form->request.contains("plan")) {
        enabled(h,IDOK,IsDlgButtonChecked(h,TREE_INCLUDE)==BST_CHECKED);return TRUE;
    }
    if(LOWORD(w)==IDOK){form->submit(h);return TRUE;}
    return FALSE;
}
void archiveTree(HWND h,Json row,Json checkout) {
    if(desktop.task.valid() || localView.merging() || !localView.amendSha.empty())return;
    ArchiveTreeForm form;
    form.restore=row.is_null();
    if(form.restore) {
        auto common=treeCommon();
        for(const auto& item:repoLibrary.removedTrees)
            if(item.at("receipt").at("tree").at("common")==common)form.choices.push_back(item);
        if(form.choices.empty())return;
    } else if(!canRemoveTree(row))return;
    form.row=row;form.checkout=checkout;
    auto answer=DialogBoxParamW(app,MAKEINTRESOURCEW(TREE_ARCHIVE_DIALOG),h,archiveTreeProc,(LPARAM)&form);
    if(form.task.valid()){desktop.operation="discardPreview";desktop.task=std::move(form.task);desktop.controls(h);}
    if(answer!=IDOK || !form.created.contains("receipt")) {
        if(checkout.is_object())set(h,STATUS,L"已取消切换，未移除工作树记录");
        return;
    }
    auto& receipt=form.created.at("receipt");
    bool saved=editLibrary(h,[&](auto& list){list.finishRemoval(receipt,form.restore);});
    auto from=form.owner+"|"+form.registered,to=form.owner+"|archive:"+receipt.value("id","");
    if(form.restore)std::swap(from,to);
    for(auto it=desktop.messages.begin();it!=desktop.messages.end();) {
        if(it->first.first!=from || desktop.messages.contains({to,it->first.second})){++it;continue;}
        auto node=desktop.messages.extract(it++);node.key().first=to;desktop.messages.insert(std::move(node));
    }
    if(desktop.draftKey.first==from)desktop.draftKey.first=to;
    desktop.notice=!saved?L"已更新工作树，本机仓库列表未能保存，请核对目录":
        form.restore?L"已恢复工作树记录    ·    "+folderName(form.registered):L"已移除工作树    ·    可从「仓库」菜单恢复";
    if(checkout.is_object() && saved) {
        checkout["removedRegistration"]=true;
        desktop.notice=L"已移除缺失记录并切换到  "+wide(checkout.value("target",""));
        desktop.start(h,std::move(checkout));
    } else if(!form.restore && form.request.at("plan").contains("fallback"))
        desktop.switchTree(h,form.request.at("plan").at("fallback"));
    else desktop.start(h,{{"op",localLog?"history":"changes"}});
}
