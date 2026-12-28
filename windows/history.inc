bool historyCommand(int id) {
    return (id>=LOG_UNDO && id<=LOG_WEB) || id==LOG_AMEND || id==LOG_BRANCH ||
           (id>=LOG_TAGS && id<=TAG_PUSH) || id==LOG_COPY_TAGS;
}
void branchFromHistory(HWND h,const Json& row);
std::wstring commitText(const std::string& raw) {
    std::wstring out;
    for(auto c:normalize(raw)) {
        out+=c;
        if(c==L'\r')out+=L'\n';
    }
    return out;
}
INT_PTR CALLBACK undoProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        q=reinterpret_cast<Json*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,wide(q->value("title","")));
        set(h,ROUTE_TITLE,wide(q->at("version").value("branch",""))+L"    ·    "+wide(q->value("sha","").substr(0,8)));
        auto parents=q->value("parents",0);
        std::wstring detail=parents==0?L"撤销首次提交后，当前分支将回到尚未提交的状态。":
            parents>1?L"这是一次合并，撤销后分支将回到第一个父提交。":L"将当前分支移回上一次提交。";
        detail+=L"磁盘文件保持不变。已有暂存内容时保留整个暂存区。\r\n";
        detail+=q->value("hasDraft",false)?L"将保留当前草稿。":L"提交摘要和说明将恢复到编辑框。";
        set(h,INFO,detail);
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(msg==WM_COMMAND && (LOWORD(w)==IDOK || LOWORD(w)==IDCANCEL)) {
        if(LOWORD(w)==IDOK)(*q)["confirmed"]=true;
        EndDialog(h,LOWORD(w));return TRUE;
    }
    return FALSE;
}
INT_PTR CALLBACK pickCommitProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        q=reinterpret_cast<Json*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        bool pick=q->at("action")=="pick";
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,wide(q->value("title","")));
        set(h,ROUTE_TITLE,wide(q->at("version").value("branch",""))+L"    ·    "+wide(q->value("sha","").substr(0,8)));
        for(const auto& entry:q->at("targets"))
            send(h,PICK_BRANCH,CB_ADDSTRING,0,(LPARAM)wide(entry.value("name","")).c_str());
        send(h,PICK_BRANCH,CB_SETCURSEL,0);
        enabled(h,PICK_BRANCH,pick);
        int parents=q->value("parents",0);
        if(parents<=1)send(h,PICK_PARENT,CB_ADDSTRING,0,(LPARAM)(parents?L"父提交":L"空目录树"));
        else for(int i=1;i<=parents;++i)
            send(h,PICK_PARENT,CB_ADDSTRING,0,(LPARAM)(L"第 "+std::to_wstring(i)+L" 个父提交").c_str());
        send(h,PICK_PARENT,CB_SETCURSEL,0);enabled(h,PICK_PARENT,parents>1);
        if(pick)CheckDlgButton(h,PICK_SWITCH,BST_CHECKED);
        else {SetWindowTextW(h,L"选择还原基准");ShowWindow(GetDlgItem(h,PICK_SWITCH),SW_HIDE);}
        set(h,INFO,pick?L"仅复制所选提交的更改，保留原分支历史。":L"还原将创建一个新提交，保留原有历史。");
        return TRUE;
    }
    if(msg!=WM_COMMAND || !q)return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK)return FALSE;
    auto row=send(h,PICK_BRANCH,CB_GETCURSEL);
    auto parent=send(h,PICK_PARENT,CB_GETCURSEL);
    if(row<0 || parent<0 || size_t(row)>=q->at("targets").size())return TRUE;
    auto entry=q->at("targets").at(row);
    (*q)["target"]=entry.at("name");(*q)["targetHead"]=entry.at("tip");
    (*q)["mainline"]=q->value("parents",0)>1?int(parent)+1:0;
    (*q)["switch"]=IsDlgButtonChecked(h,PICK_SWITCH)==BST_CHECKED;
    EndDialog(h,IDOK);return TRUE;
}
INT_PTR CALLBACK replayProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        q=reinterpret_cast<Json*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        bool pick=q->at("action")=="pick";
        SetWindowTextW(h,pick?L"确认拣选提交":L"确认还原更改");
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,(pick?L"拣选到  ":L"还原到分支  ")+wide(q->value("target","")));
        auto route=wide(q->value("sha","").substr(0,8))+L"    ·    "+wide(q->value("title",""));
        if(q->value("mainline",0)>0)route=L"相对父提交 "+std::to_wstring(q->value("mainline",0))+L"    ·    "+route;
        set(h,ROUTE_TITLE,route);
        set(h,MERGE_NOTE,pick?L"保留原作者    "+wide(q->value("originalAuthor",""))+L"  <"+wide(q->value("originalEmail",""))+L">":
            L"将创建反向提交，保留原提交和之后的历史。");
        set(h,AUTHOR_NAME,wide(q->value("author","")));set(h,AUTHOR_EMAIL,wide(q->value("email","")));
        send(h,BODY_INPUT,EM_SETLIMITTEXT,1024*1024);
        auto message=commitText(q->value("message",""));
        set(h,BODY_INPUT,message);
        set(h,IDOK,pick?L"确认拣选":L"确认还原");
        if(text(h,BODY_INPUT)!=message) {
            set(h,INFO,L"无法完整读取提交说明，请取消并检查原提交。");enabled(h,IDOK,false);
        } else set(h,INFO,pick?(q->value("switch",true)?L"完成后切换到目标分支。不会推送。":L"保留当前分支和工作区。不会推送。"):
            L"仅修改本地分支与工作区。不会推送。");
        SetFocus(GetDlgItem(h,BODY_INPUT));send(h,BODY_INPUT,EM_SETSEL,0,0);
        return FALSE;
    }
    if(msg!=WM_COMMAND || !q)return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK || !IsWindowEnabled(GetDlgItem(h,IDOK)))return FALSE;
    if(text(h,BODY_INPUT).find_first_not_of(L" \r\n\t")==std::wstring::npos ||
       text(h,AUTHOR_NAME).empty() || text(h,AUTHOR_EMAIL).find(L'@')==std::wstring::npos) {
        set(h,INFO,L"请填写提交说明、提交者姓名和有效邮箱。");return TRUE;
    }
    auto message=readField(h,BODY_INPUT);
    message.erase(std::remove(message.begin(),message.end(),'\r'),message.end());
    (*q)["message"]=message;(*q)["author"]=readField(h,AUTHOR_NAME);(*q)["email"]=readField(h,AUTHOR_EMAIL);
    (*q)["confirmed"]=true;(*q)["op"]="replay";EndDialog(h,IDOK);return TRUE;
}
