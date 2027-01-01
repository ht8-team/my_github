bool conflictText(HWND h,std::wstring& value,int field=CONFLICT_EDITOR) {
    if(!GetDlgItem(h,field))return false;
    GETTEXTLENGTHEX len{GTL_NUMCHARS|GTL_PRECISE,1200};
    auto n=send(h,field,EM_GETTEXTLENGTHEX,(WPARAM)&len);
    if(n<0 || n>2*1024*1024)return false;
    value.resize(size_t(n)+1);
    GETTEXTEX get{DWORD(value.size()*sizeof(wchar_t)),GT_DEFAULT,1200,nullptr,nullptr};
    auto read=send(h,field,EM_GETTEXTEX,(WPARAM)&get,(LPARAM)value.data());
    if(read!=n)return false;
    value.resize(size_t(read));
    return true;
}
bool loadConflictText(HWND h,int field,const std::wstring& content,bool editable) {
    auto edit=GetDlgItem(h,field);
    send(h,field,EM_EXLIMITTEXT,0,1024*1024);
    send(h,field,EM_SETBKGNDCOLOR,0,surface);
    send(h,field,WM_SETFONT,(WPARAM)mono,TRUE);
    auto inset=px(h,10);
    SendMessageW(edit,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(inset,inset));
    PlainTextStream input{reinterpret_cast<const BYTE*>(content.data()),content.size()*sizeof(wchar_t)};
    EDITSTREAM stream{reinterpret_cast<DWORD_PTR>(&input),0,PlainTextStream::read};
    SendMessageW(edit,EM_STREAMIN,SF_TEXT|SF_UNICODE,(LPARAM)&stream);
    std::wstring loaded;
    bool complete=!stream.dwError && !input.remaining && conflictText(h,loaded,field) && loaded==content;
    CHARFORMAT2W fmt{};
    fmt.cbSize=sizeof fmt;fmt.dwMask=CFM_COLOR;fmt.crTextColor=ink;
    SendMessageW(edit,EM_SETCHARFORMAT,SCF_ALL,(LPARAM)&fmt);
    size_t first=0,markers=0;
    for(size_t pos=0;pos<content.size() && markers<256;) {
        auto end=content.find(L'\r',pos);
        if(end==std::wstring::npos)end=content.size();
        auto line=std::wstring_view(content).substr(pos,end-pos);
        if(line.starts_with(L"<<<<<<<") || line.starts_with(L"|||||||") || line.starts_with(L"=======") || line.starts_with(L">>>>>>>")) {
            if(!markers++)first=pos;
            CHARRANGE where{LONG(pos),LONG(end)};
            SendMessageW(edit,EM_EXSETSEL,0,(LPARAM)&where);
            fmt.dwMask=CFM_COLOR|CFM_BOLD|CFM_BACKCOLOR;fmt.dwEffects=CFE_BOLD;
            fmt.crTextColor=line.front()==L'<'?accent:line.front()==L'>'?(dark?RGB(86,211,100):RGB(26,127,55)):muted;
            fmt.crBackColor=line.front()==L'<'?highlight:line.front()==L'>'?(dark?RGB(20,56,39):RGB(218,251,225)):canvas;
            SendMessageW(edit,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&fmt);
        }
        pos=end+1;
    }
    SendMessageW(edit,EM_SETSEL,first,first);SendMessageW(edit,EM_SCROLLCARET,0,0);
    SendMessageW(edit,EM_EMPTYUNDOBUFFER,0,0);SendMessageW(edit,EM_SETREADONLY,!editable || !complete,0);
    return complete;
}
void fitConflictLabel(HWND h,int field,int action) {
    auto label=GetDlgItem(h,field);
    RECT area{},button{};GetWindowRect(label,&area);GetWindowRect(GetDlgItem(h,action),&button);
    SetWindowPos(label,nullptr,0,0,button.left-area.left-px(h,8),area.bottom-area.top,SWP_NOMOVE|SWP_NOZORDER);
    ShowWindow(GetDlgItem(h,action),SW_SHOW);
}
void displayConflict(HWND h,const Json& file) {
    auto content=normalize(file.value("draftText",file.value("content","此文件无法显示三方文本。请选择保留哪一侧的完整文件。")));
    bool writable=loadConflictText(h,CONFLICT_EDITOR,content,file.contains("content")) && file.contains("content");
    enabled(h,IDOK,writable);
    if(file.value("rebase",false)) {
        fitConflictLabel(h,INFO,REBASE_PAUSE);
        if(writable) {
            fitConflictLabel(h,HEADING,CONFLICT_TOGGLE);
            auto start=file.value("selectionStart",-1),end=file.value("selectionEnd",-1);
            if(start>=0 && end>=start && size_t(end)<=content.size()) {
                send(h,CONFLICT_EDITOR,EM_SETSEL,start,end);
                send(h,CONFLICT_EDITOR,EM_SCROLLCARET);
            }
        }
        enabled(h,REBASE_PAUSE,writable || !file.contains("content"));
        set(h,INFO,writable && file.value("resumed",false)?L"已恢复上次保存的内容。可以查看原始冲突，再继续编辑。":
            writable?L"移除冲突标记后采用编辑结果，也可以先保存草稿，稍后继续。":
            L"选择要保留的完整版本，或暂停后再处理。");
        return;
    }
    if(file.value("external",false)) {
        set(h,IDOK,L"保存并暂存");
        set(h,INFO,writable && file.value("externalRebase",false)?L"正在编辑工作区文件。新基底包含此前已重放的提交。采用任一版本会立即暂存。":
            writable && file.value("externalPick",false)?L"移除冲突标记后保存，或选择当前分支和拣选提交中的一个完整版本并暂存。":
            writable?L"这里显示工作区的实际内容。移除冲突标记后保存，或选择一侧的完整版本。":
            L"此文件不支持文本编辑。选择一侧将覆盖工作区并暂存，取消可保留现状。");
        return;
    }
    set(h,INFO,writable?L"编辑三方文本并移除所有冲突标记，或直接采用一侧的完整文件。选择只在最终确认后写入。":
        L"请选择一侧的完整版本。取消将放弃此次操作，不改动工作区。");
}
struct ConflictContext {
    Json& item;
    Json* request=nullptr;
    const Json* plan=nullptr;
    bool loaded=false,viewing=false;
    std::wstring hint;
    std::optional<RebaseQueue> queue;
};
INT_PTR CALLBACK conflictProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto context=reinterpret_cast<ConflictContext*>(msg==WM_INITDIALOG?l:GetWindowLongPtrW(h,DWLP_USER));
    if(!context)return FALSE;
    auto item=&context->item;
    if(msg==WM_INITDIALOG) {
        SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,wide(item->value("path","")));
        set(h,ROUTE_TITLE,wide(item->value("caption","")));
        bool rebasing=item->value("rebase",false) || item->value("externalRebase",false);
        if(rebasing) {
            SetWindowTextW(h,item->value("externalRebase",false)?L"解决外部变基冲突":
                item->value("resumed",false)?L"继续解决变基冲突":L"解决变基冲突");
            set(h,CHOOSE_OURS,item->value("ours",false)?L"使用新基底版本":L"保留基底删除");
            set(h,CHOOSE_THEIRS,item->value("theirs",false)?L"使用重放版本":L"保留提交删除");
        } else if(item->value("externalPick",false)) {
            SetWindowTextW(h,L"解决外部拣选冲突");
            set(h,CHOOSE_OURS,item->value("ours",false)?L"使用当前版本":L"保留当前删除");
            set(h,CHOOSE_THEIRS,item->value("theirs",false)?L"使用拣选版本":L"保留拣选删除");
            set(h,QUEUE_OPEN,L"拣选队列…");
        } else {
            if(!item->value("ours",false))set(h,CHOOSE_OURS,L"当前侧已删除");
            if(!item->value("theirs",false))set(h,CHOOSE_THEIRS,L"来源侧已删除");
        }
        // Keep the caret at the first conflict. The dialog manager would
        // otherwise select the whole file when assigning initial focus.
        SetFocus(GetDlgItem(h,CONFLICT_EDITOR));
        displayConflict(h,*item);
        if(context->queue) {
            if(!(GetWindowLongPtrW(GetDlgItem(h,CONFLICT_TOGGLE),GWL_STYLE)&WS_VISIBLE)) {
                RECT area{};GetWindowRect(GetDlgItem(h,CONFLICT_TOGGLE),&area);
                MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&area),2);
                SetWindowPos(GetDlgItem(h,QUEUE_OPEN),nullptr,area.left,area.top,area.right-area.left,area.bottom-area.top,SWP_NOZORDER);
            }
            fitConflictLabel(h,HEADING,QUEUE_OPEN);
        }
        return FALSE;
    }
    if(msg!=WM_COMMAND || !item)return FALSE;
    int id=LOWORD(w);
    if(id==QUEUE_OPEN && context->queue) {
        context->queue->open(h);
        SetFocus(GetDlgItem(h,context->viewing?CONFLICT_ORIGINAL:CONFLICT_EDITOR));return TRUE;
    }
    // Keep a separate read-only Rich Edit so inspection never replaces the
    // working buffer, moves its selection, or clears its native undo stack.
    if(id==CONFLICT_TOGGLE && item->value("rebase",false) && item->contains("content") &&
       IsWindowVisible(GetDlgItem(h,CONFLICT_TOGGLE))) {
        if(!context->loaded) {
            if(!loadConflictText(h,CONFLICT_ORIGINAL,normalize(item->value("content","")),false)) {
                set(h,INFO,L"无法完整显示原始冲突，当前编辑内容已保留。");return TRUE;
            }
            context->loaded=true;
        }
        context->viewing=!context->viewing;
        const bool original=context->viewing;
        if(original)context->hint=text(h,INFO);
        set(h,INFO,original?L"只读预览。返回编辑后可以继续处理，刚才的编辑已保留。":context->hint);
        set(h,CONFLICT_TOGGLE,original?L"返回编辑":L"查看原始冲突");
        int field=original?CONFLICT_ORIGINAL:CONFLICT_EDITOR;
        ShowWindow(GetDlgItem(h,original?CONFLICT_EDITOR:CONFLICT_ORIGINAL),SW_HIDE);
        ShowWindow(GetDlgItem(h,field),SW_SHOW);
        for(int button:{CHOOSE_OURS,CHOOSE_THEIRS,IDOK,REBASE_PAUSE})enabled(h,button,!original);
        ShowWindow(GetDlgItem(h,IDCANCEL),original?SW_HIDE:SW_SHOW);
        SetFocus(GetDlgItem(h,field));
        return TRUE;
    }
    if(context->viewing) {
        if(id==IDCANCEL)send(h,CONFLICT_TOGGLE,BM_CLICK);
        return TRUE;
    }
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(id==REBASE_PAUSE && item->value("rebase",false) && context->request && context->plan &&
       IsWindowEnabled(GetDlgItem(h,REBASE_PAUSE))) {
        try {
            auto& q=*context->request;
            auto saved=rebaseDraft::checkpoint(q,*context->plan,*item);
            if(item->contains("content")) {
                std::wstring input;
                if(!conflictText(h,input) || wide(toUtf8(input))!=input) {
                    set(h,INFO,L"无法完整读取编辑内容，请检查文字后再暂停。");return TRUE;
                }
                saved["text"]=toUtf8(input);
                CHARRANGE selection{};
                send(h,CONFLICT_EDITOR,EM_EXGETSEL,0,(LPARAM)&selection);
                saved["selectionStart"]=selection.cpMin;saved["selectionEnd"]=selection.cpMax;
            }
            rebaseDraft::update(q.at("draftScope"),q.value("draftRevision",""),std::move(saved));
            q["paused"]=true;
            EndDialog(h,REBASE_PAUSE);
        } catch(const std::length_error&) {
            set(h,INFO,L"草稿超过 1 MiB，请在本次预览中继续处理。");
        } catch(...) {
            set(h,INFO,L"保存失败。请检查磁盘空间或其他窗口已保存的草稿。");
        }
        return TRUE;
    }
    if(id==CHOOSE_OURS || id==CHOOSE_THEIRS) {
        if(item->value("external",false)) {
            auto action=item->value(id==CHOOSE_OURS?"ours":"theirs",false)?
                L"用所选版本覆盖工作区文件并暂存？":L"删除工作区文件并暂存删除结果？";
            auto prompt=std::wstring(action)+L"\n\n"+wide(item->value("path",""))+L"\n当前手工编辑会丢失。";
            if(MessageBoxW(h,prompt.c_str(),L"确认解决冲突",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return TRUE;
        }
        (*item)["answer"]={{"choice",id==CHOOSE_OURS?"ours":"theirs"}};
        EndDialog(h,IDOK);return TRUE;
    }
    if(id!=IDOK || !IsWindowEnabled(GetDlgItem(h,IDOK)))return FALSE;
    std::wstring value;
    if(!conflictText(h,value)) {
        set(h,INFO,L"无法完整读取编辑结果，请重试或取消编辑。");return TRUE;
    }
    for(auto marker:{L"<<<<<<<",L"|||||||",L"=======",L">>>>>>>"}) {
        auto pos=value.starts_with(marker)?0:value.find(std::wstring(L"\r")+marker);
        if(pos==std::wstring::npos)continue;
        set(h,INFO,L"还有冲突标记。请保留需要的内容，删除标记行后再继续。");
        SetFocus(GetDlgItem(h,CONFLICT_EDITOR));
        send(h,CONFLICT_EDITOR,EM_SETSEL,pos,pos+8);send(h,CONFLICT_EDITOR,EM_SCROLLCARET);return TRUE;
    }
    std::replace(value.begin(),value.end(),L'\r',L'\n');
    const auto& original=item->at("content").get_ref<const std::string&>();
    if(item->value("external",false) && normalize(original)==normalize(toUtf8(value))) {
        (*item)["answer"]={{"choice","edit"},{"content",original}};
        EndDialog(h,IDOK);return TRUE;
    }
    if(original.find("\r\n")!=std::string::npos) {
        std::wstring crlf;
        for(auto c:value){if(c==L'\n')crlf+=L'\r';crlf+=c;}
        value=std::move(crlf);
    }
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),int(value.size()),nullptr,0,nullptr,nullptr);
    if((!n && !value.empty()) || n>1024*1024){set(h,INFO,L"编辑结果无法保存为 1 MiB 以内的 UTF-8 文本");return TRUE;}
    std::string data(n,'\0');
    if(n)WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),int(value.size()),data.data(),n,nullptr,nullptr);
    (*item)["answer"]={{"choice","edit"},{"content",std::move(data)}};
    EndDialog(h,IDOK);return TRUE;
}
INT_PTR CALLBACK mergeProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        q=reinterpret_cast<Json*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        bool ff=q->value("mode","")=="fastForward",squash=q->value("squash",false);
        auto from=wide(q->value("target","")),to=wide(q->at("version").value("branch",""));
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,from+L"   →   "+to);
        auto resolved=q->at("answers").size();
        auto detail=std::to_wstring(q->value("commits",0))+L" 个提交    ·    "+wide(q->value("targetHead","").substr(0,8));
        if(resolved)detail+=L"    ·    已处理 "+std::to_wstring(resolved)+L" 个冲突";
        set(h,ROUTE_TITLE,detail);
        set(h,MERGE_NOTE,ff?L"可快进到来源版本，无需创建新的提交。":squash?L"将来源更改合并成一个新提交。":L"将保留双方的提交历史，并创建双亲合并提交。");
        set(h,IDOK,ff?L"快进合并":squash?L"压缩合并":L"确认合并");
        if(ff)set(h,INFO,L"仅更新当前本地分支与工作区，不会推送。");
        else {
            set(h,SUBJECT_INPUT,(squash?L"Squash ":L"Merge ")+from+L" into "+to);
            set(h,AUTHOR_NAME,wide(q->value("author","")));set(h,AUTHOR_EMAIL,wide(q->value("email","")));
        }
        if(q->contains("defaultUpdate")) {
            const auto& source=q->at("defaultUpdate");
            auto kind=source.value("kind","");
            set(h,HEADING,ff?L"快进当前分支":L"创建合并提交");
            set(h,SYNC_FROM,from);set(h,SYNC_TO,to);
            std::wstring note;
            if(kind=="parent")note=L"直接上游    ·    已抓取并核对上游默认分支";
            else if(kind=="origin")note=L"远程跟踪分支    ·    使用上次抓取的版本，本次未联网";
            else if(source.value("tracked",false))note=L"本地分支    ·    跟踪 origin/"+wide(source.value("defaultBranch",""));
            else note=source.value("known",false)?L"本地分支    ·    与 origin 默认分支同名":L"本地默认分支    ·    未设置 origin/HEAD";
            set(h,MERGE_NOTE,note);
            set(h,INFO,ff?L"只更新当前分支和工作区，不创建新提交，也不推送。":
                L"保留双方的提交历史。仅写入当前本地分支，不会推送。");
            set(h,IDOK,ff?L"快进更新":L"合并并更新");
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        return TRUE;
    }
    if(msg!=WM_COMMAND || !q)return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK)return FALSE;
    if(q->value("mode","")!="fastForward") {
        if(text(h,SUBJECT_INPUT).empty() || text(h,AUTHOR_NAME).empty() || text(h,AUTHOR_EMAIL).find(L'@')==std::wstring::npos) {
            set(h,INFO,L"请先填写提交说明、姓名和有效邮箱。");return TRUE;
        }
        (*q)["message"]=readField(h,SUBJECT_INPUT);(*q)["author"]=readField(h,AUTHOR_NAME);(*q)["email"]=readField(h,AUTHOR_EMAIL);
    }
    (*q)["confirmed"]=true;(*q)["op"]="merge";EndDialog(h,IDOK);return TRUE;
}
bool resolveFiles(HWND h,Json& request,Json& plan) {
    request["answers"]=Json::object();
    auto& conflicts=plan.at("conflicts");
    size_t position=0;
    Json resume=request.contains("resume")?std::move(request.at("resume")):Json(nullptr);
    request.erase("resume");
    for(auto& item:conflicts) {
        auto action=request.value("action","");
        auto current=action=="pick"?request.value("target",""):request.at("version").value("branch","");
        auto incoming=action.empty()?request.value("target",""):plan.value("conflictSha",request.value("sha","")).substr(0,8);
        if(request.contains("compare"))incoming=request.value("compare","")+"  "+incoming;
        auto side=request.contains("createBase")?"新分支 "+current+"（基于 "+request.value("createBase","")+"）":"当前 "+current;
        if(request.contains("createBase") && request.value("createBase","").empty())side="新分支 "+current;
        if(request.contains("pullBase"))side+=" · PR #"+request.at("pullBase").value("number","");
        if(action=="rebase") {
            if(resume.is_object()) {
                const auto& path=item.at("path").get_ref<const std::string&>();
                if(position<resume.at("answers").size()) {
                    request["answers"][path]=std::move(resume.at("answers").at(path));
                    ++position;continue;
                }
                if(resume.contains("text")) {
                    item["draftText"]=std::move(resume.at("text"));
                    item["selectionStart"]=resume.value("selectionStart",-1);
                    item["selectionEnd"]=resume.value("selectionEnd",-1);
                }
                item["resumed"]=true;resume=nullptr;
            }
            item["rebase"]=true;
            side="新基底 "+request.value("target","");
            incoming=current+"  "+incoming;
        }
        std::string prefix;
        if(plan.contains("position"))prefix=std::string(action=="rebase"?"变基 ":action=="squash"?"压缩重放 ":action=="reorder"?"重排 ":"拣选 ")+
            std::to_string(plan.value("position",0))+" / "+
            std::to_string(plan.contains("total")?plan.at("total").get<size_t>():request.at("picks").size())+"    ·    ";
        item["caption"]=prefix+"冲突 "+std::to_string(++position)+" / "+std::to_string(conflicts.size())+
            "    ·    "+side+(action=="revert"?"    ·    还原至提交前 ":"    ·    来源 ")+incoming;
        ConflictContext context{item,&request,&plan};
        if(action=="rebase")context.queue.emplace(RebaseQueue::native(request,plan));
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(CONFLICT_DIALOG),h,conflictProc,(LPARAM)&context)!=IDOK)return false;
        request["answers"][item.at("path").get<std::string>()]=std::move(item.at("answer"));
    }
    return true;
}
bool confirmMerge(HWND h,Json& request,Json& plan) {
    request["mode"]=plan.at("mode");request["targetHead"]=plan.at("targetHead");
    request["commits"]=plan.at("commits");
    if(!resolveFiles(h,request,plan))return false;
    bool ff=plan.at("mode")=="fastForward";
    int dialog=request.contains("defaultUpdate")?(ff?UPDATE_FAST_DIALOG:UPDATE_MERGE_DIALOG):
        (ff?MERGE_FAST_DIALOG:MERGE_DIALOG);
    return DialogBoxParamW(app,MAKEINTRESOURCEW(dialog),h,mergeProc,(LPARAM)&request)==IDOK;
}
