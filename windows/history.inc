bool historyCommand(int id) {
    return (id>=LOG_UNDO && id<=LOG_WEB) || id==LOG_COPY_WEB || id==LOG_AMEND || id==LOG_BRANCH || id==LOG_RESET || id==LOG_CHECKOUT ||
           (id>=LOG_TAGS && id<=TAG_PUSH) || id==LOG_COPY_TAGS || id==LOG_SQUASH || id==LOG_UNDO_REWRITE || id==LOG_REORDER;
}
void historyLinkMenu(HMENU menu,bool available,bool file) {
    auto flags=MF_STRING|(available?MF_ENABLED:MF_GRAYED);
    AppendMenuW(menu,flags,LOG_WEB,L"在 GitHub 上查看");
    AppendMenuW(menu,flags,LOG_COPY_WEB,file?L"复制文件差异链接":L"复制提交链接");
}
void useHistoryLink(HWND h,int command,const std::string& url) {
    if(url.empty()){set(h,STATUS,L"无法确认此提交在 origin 上，请先抓取并刷新历史");return;}
    if(command==LOG_COPY_WEB) {
        Reader copy;copy.original=url;
        copy.copy(h,url.find("#diff-")==url.npos?L"已复制提交链接":L"已复制文件差异链接");
    } else if(command==LOG_WEB && !browser(h,url))set(h,STATUS,L"无法打开默认浏览器，请复制链接");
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
INT_PTR CALLBACK historyMoveProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        const auto& plan=*reinterpret_cast<const Json*>(l);
        const auto& version=plan.at("version");
        styleDialog(h,plan.value("mode","")=="fastForward");
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        if(plan.value("op","")=="undoPick") {
            bool created=plan.value("created",false);
            auto source=plan.value("source",""),target=plan.value("target","");
            bool returning=source!=target && version.at("branch")==target;
            SetWindowTextW(h,L"撤销拣选");
            set(h,HEADING,L"撤销拣选到 "+wide(target)+L" 的 "+std::to_wstring(plan.value("count",0))+L" 个提交？");
            set(h,ROUTE_TITLE,wide(plan.value("commit","").substr(0,8))+
                (created?L"    ·    本次拣选新建的分支":L"    →    "+wide(plan.value("previous","").substr(0,8))));
            send(h,RESET_RANGE,WM_SETFONT,(WPARAM)compactBold,TRUE);
            set(h,RESET_RANGE,created?L"将删除本次新建的本地分支。":L"将恢复目标分支在本次拣选前的位置。");
            std::wstring effect=returning?L"将先切回 "+wide(source)+L"。":
                source==target?L"将同步恢复当前工作区和暂存区。":L"当前工作区和暂存区保持不变。";
            set(h,INFO,effect+L"\r\n操作仅在本机执行，不会推送。");
            set(h,IDOK,L"撤销拣选");
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(plan.value("op","")=="undoRebase" || plan.value("mode","")=="fastForward") {
            bool undo=plan.value("op","")=="undoRebase";
            SetWindowTextW(h,undo?L"撤销变基":L"快进当前分支");
            auto branch=wide(version.value("branch",""));
            set(h,HEADING,undo?L"恢复变基前的 "+branch+L"？":L"快进 "+branch+L" 到 "+wide(plan.value("target",""))+L"？");
            set(h,ROUTE_TITLE,wide(version.value("head","").substr(0,8))+L"    →    "+
                wide(plan.value(undo?"previous":"targetHead","").substr(0,8)));
            send(h,RESET_RANGE,WM_SETFONT,(WPARAM)compactBold,TRUE);
            set(h,RESET_RANGE,undo?L"将恢复原来的提交历史、工作区和暂存区。":
                L"引入 "+std::to_wstring(plan.value("commits",0))+L" 个提交，无需重放本地提交。");
            set(h,INFO,undo?L"仅在工作区干净且恢复记录仍匹配时执行。不会更新其他分支或推送。":
                L"仅更新当前分支和工作区，不会推送。可在分支菜单中撤销。");
            set(h,IDOK,undo?L"撤销变基":L"确认快进");
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(plan.value("op","")=="undoSquash" || plan.value("op","")=="undoReorder") {
            bool reorder=plan.at("op")=="undoReorder";
            SetWindowTextW(h,reorder?L"撤销重排":L"撤销压缩");
            set(h,HEADING,reorder?L"恢复重排前的提交顺序？":L"恢复压缩前的提交？");
            set(h,ROUTE_TITLE,wide(version.value("branch",""))+L"    ·    "+wide(version.value("head","").substr(0,8))+
                L"  →  "+wide(plan.value("previous","").substr(0,8)));
            send(h,RESET_RANGE,WM_SETFONT,(WPARAM)compactBold,TRUE);
            set(h,RESET_RANGE,reorder?L"将恢复原来的提交顺序及提交 ID。":L"将恢复原来的 "+std::to_wstring(plan.value("count",0))+L" 个提交及后续历史。");
            set(h,INFO,L"仅恢复当前本地分支。文件和暂存区不会改变。\r\n如果分支或原位置已变化，操作会停止。");
            set(h,IDOK,reorder?L"撤销重排":L"撤销压缩");
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(plan.value("op","")=="checkoutCommit") {
            SetWindowTextW(h,L"检出此提交");
            set(h,HEADING,L"检出 "+wide(plan.value("target","").substr(0,8))+L"？");
            set(h,ROUTE_TITLE,L"当前位置    "+wide(version.value("branch","")));
            send(h,RESET_RANGE,WM_SETFONT,(WPARAM)compactBold,TRUE);
            set(h,RESET_RANGE,L"目标提交    "+wide(plan.value("title","")));
            set(h,INFO,L"文件将切换到此版本，已有分支不会移动。\r\n你将处于分离 HEAD 状态。按 Ctrl+B 切回分支，或按 Ctrl+Shift+N 从此版本新建分支。");
            set(h,IDOK,L"检出提交");
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        set(h,HEADING,L"从当前分支移除 "+std::to_wstring(plan.at("count").get<size_t>())+L" 个提交？");
        set(h,ROUTE_TITLE,wide(version.value("head","").substr(0,8))+L"  →  "+wide(plan.value("sha","").substr(0,8))+
            L"     ·     "+wide(version.value("branch","")));
        send(h,RESET_RANGE,WM_SETFONT,(WPARAM)compactBold,TRUE);
        set(h,RESET_RANGE,L"目标提交    "+wide(plan.value("title","")));
        std::wstring detail=plan.value("keptIndex",false)?L"已有暂存内容，将保留整个暂存区。":
            L"回退的改动将回到「变更」，可重新勾选提交。";
        detail+=plan.value("dirty",false)?L"\r\n现有磁盘文件和未提交的修改都会保留。":L"\r\n磁盘文件保持不变。";
        detail+=L"原位置保存在 ORIG_HEAD。";
        set(h,INFO,detail);
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(msg==WM_COMMAND && (LOWORD(w)==IDOK || LOWORD(w)==IDCANCEL)) {
        EndDialog(h,LOWORD(w));return TRUE;
    }
    return FALSE;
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
bool pickDestination(HWND h,Json& q,bool create=false,bool switchAfter=true);
std::wstring parentCaption(int position) {
    return L"第 "+std::to_wstring(position)+L" 个父提交";
}
void setParentChoice(HWND h,Json& q,int position) {
    if(position<1 || position>q.value("parents",0))return;
    q["mainline"]=position;
    set(h,PICK_PARENT,parentCaption(position));
}
void chooseParent(HWND h,Json& q) {
    auto menu=CreatePopupMenu();
    if(!menu)return;
    auto count=q.value("parents",0);
    for(int i=1;i<=count;++i)
        AppendMenuW(menu,MF_STRING|(q.value("mainline",0)==i?MF_CHECKED:0),i,parentCaption(i).c_str());
    setParentChoice(h,q,popup(h,PICK_PARENT,menu));
}
INT_PTR CALLBACK revertParentProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        q=reinterpret_cast<Json*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,wide(q->value("title","")));
        if(q->value("action","")=="pick") {
            SetWindowTextW(h,L"选择拣选基准");
            set(h,INFO,L"拣选到  "+wide(q->value("target","")));
        }
        setParentChoice(h,*q,1);
        return TRUE;
    }
    if(msg!=WM_COMMAND || !q)return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)==PICK_PARENT){chooseParent(h,*q);return TRUE;}
    if(LOWORD(w)!=IDOK)return FALSE;
    if(!q->contains("mainline"))return TRUE;
    EndDialog(h,IDOK);return TRUE;
}
INT_PTR CALLBACK replayProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        q=reinterpret_cast<Json*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        bool pick=q->at("action")=="pick";
        SetWindowTextW(h,pick?L"确认拣选提交":L"确认还原更改");
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        bool creating=q->contains("createBase");
        set(h,HEADING,(creating?L"新建并拣选到  ":pick?L"拣选到  ":L"还原到分支  ")+wide(q->value("target","")));
        auto route=wide(q->value("sha","").substr(0,8))+L"    ·    "+wide(q->value("title",""));
        if(q->value("mainline",0)>0)route=L"相对父提交 "+std::to_wstring(q->value("mainline",0))+L"    ·    "+route;
        if(q->contains("compare"))route=wide(q->value("compare",""))+L"    ·    "+route;
        if(q->contains("pullBase"))route=L"PR #"+wide(q->at("pullBase").value("number",""))+L"    ·    "+route;
        set(h,ROUTE_TITLE,route);
        set(h,MERGE_NOTE,pick?L"保留原作者    "+wide(q->value("originalAuthor",""))+L"  <"+wide(q->value("originalEmail",""))+L">":
            L"将创建反向提交，保留原提交和之后的历史。");
        set(h,AUTHOR_NAME,wide(q->value("author","")));set(h,AUTHOR_EMAIL,wide(q->value("email","")));
        send(h,BODY_INPUT,EM_SETLIMITTEXT,1024*1024);
        auto message=commitText(q->value("message",""));
        set(h,BODY_INPUT,message);
        set(h,IDOK,creating?L"新建并拣选":pick?L"确认拣选":L"确认还原");
        if(q->at("action")=="finishMerge") {
            SetWindowTextW(h,L"完成合并");
            set(h,HEADING,L"合并到  "+wide(q->at("version").value("branch","")));
            set(h,ROUTE_TITLE,L"当前  "+wide(q->at("version").value("head","").substr(0,8))+
                L"    ·    来源  "+wide(q->value("mergeHead","").substr(0,8)));
            set(h,MERGE_NOTE,L"提交全部 "+std::to_wstring(q->value("staged",0))+L" 项暂存变更，保留未暂存文件。");
            set(h,INFO,L"创建本地双亲合并提交。取消后保留已解决的文件，可稍后继续。");
            set(h,IDOK,L"完成合并");
            if(text(h,BODY_INPUT)!=message){set(h,INFO,L"无法完整显示合并说明，请在原工具中完成。");enabled(h,IDOK,false);}
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(text(h,BODY_INPUT)!=message) {
            set(h,INFO,L"无法完整读取提交说明，请取消并检查原提交。");enabled(h,IDOK,false);
        } else if(creating) {
            auto base=wide(q->value("createBase",""));
            if(q->contains("pullBase"))base=L"PR #"+wide(q->at("pullBase").value("number",""))+L"（仅本地）";
            else if(base.empty())base=L"所选提交的父提交";
            set(h,INFO,(q->value("switch",true)?L"完成后切换至新分支。":L"保留当前分支和工作区。")+
                std::wstring(L"起点 ")+wide(q->value("targetHead","").substr(0,8))+L"  ·  "+base);
        } else if(pick && q->at("target")==q->at("version").at("branch")) {
            set(h,INFO,L"将在当前分支创建一个提交并更新工作区。不会推送。");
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
    (*q)["confirmed"]=true;(*q)["op"]=q->at("action")=="finishMerge"?"finishMerge":"replay";EndDialog(h,IDOK);return TRUE;
}
