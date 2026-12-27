auto& draftsForCurrentAccount() {
    return workspaces[accounts.at(selected).at("id").get<std::string>()].drafts;
}
std::string draftKey(const Json& q) {
    auto key=Json::array();
    for(auto field:{"repo","number","action","sha","path","ref","side","line"})
        key.push_back(q.value(field,Json(nullptr)));
    return key.dump();
}
std::wstring editorText(const std::string& original) {
    std::wstring result;
    for(auto c:wide(original)) {
        if(c==L'\n' && (result.empty() || result.back()!=L'\r'))result+=L'\r';
        result+=c;
    }
    return result;
}
void configureForm(HWND h,const Editor& e) {
    auto& q=e.data;
    auto action=q.value("action","");
    bool create=action=="createFile",file=create || action=="editFile",dispatch=action=="dispatch";
    auto who=wide("@"+accounts[selected].value("login","")+"   →   "+q.value("target",q.value("repo","")));
    if(q.contains("context"))who+=L"\r\n"+wide(q.value("context",""));
    set(h,INFO,who);
    ShowWindow(GetDlgItem(h,FILE_PATH_INPUT),create?SW_SHOW:SW_HIDE);
    send(h,FILE_PATH_INPUT,EM_SETCUEBANNER,TRUE,(LPARAM)L"仓库内路径，例如 docs/start.md");
    send(h,BODY_INPUT,EM_SETLIMITTEXT,2*1024*1024);
    if(file || dispatch)send(h,BODY_INPUT,WM_SETFONT,(WPARAM)mono,TRUE);
    auto& drafts=draftsForCurrentAccount();
    auto saved=drafts.find(draftKey(q));
    if(saved!=drafts.end()) {
        set(h,SUBJECT_INPUT,saved->second.title);
        set(h,BODY_INPUT,saved->second.body);
        set(h,FILE_PATH_INPUT,saved->second.path);
    } else if(dispatch)set(h,SUBJECT_INPUT,wide(q.value("ref","")));
    else if(action=="editFile") {
        auto content=editorText(reader.original);
        set(h,BODY_INPUT,content);
        if(text(h,BODY_INPUT)!=content) {
            set(h,INFO,L"无法完整加载文件，请关闭后重新打开");
            enabled(h,IDOK,false);
        }
    }
    bool issue=q.value("op","")!="mutate";
    if(!issue) {
        SetWindowTextW(h,wide(q.value("label","")).c_str());
        set(h,IDOK,L"继续");
    }
    auto hint=issue?L"问题描述":wide(q.value("input",""));
    ShowWindow(GetDlgItem(h,SUBJECT_INPUT),issue || file || dispatch?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(h,BODY_INPUT),hint.empty()?SW_HIDE:SW_SHOW);
    send(h,SUBJECT_INPUT,EM_SETCUEBANNER,TRUE,(LPARAM)(file?L"提交说明":dispatch?L"分支或标签":L"标题"));
    send(h,BODY_INPUT,EM_SETCUEBANNER,TRUE,(LPARAM)hint.c_str());
    if(!hint.empty() && !issue && !file && !q.contains("context"))set(h,INFO,who+L"\r\n"+hint);
    // Expand multiline input into unused space for comments and reviews.
    if(!create && !hint.empty()) {
        RECT rect{};
        GetWindowRect(GetDlgItem(h,BODY_INPUT),&rect);
        MapWindowPoints(HWND_DESKTOP,h,(POINT*)&rect,2);
        RECT first{};
        GetWindowRect(GetDlgItem(h,FILE_PATH_INPUT),&first);
        MapWindowPoints(HWND_DESKTOP,h,(POINT*)&first,2);
        bool subject=file || issue || dispatch;
        if(subject)MoveWindow(GetDlgItem(h,SUBJECT_INPUT),first.left,first.top,first.right-first.left,first.bottom-first.top,TRUE);
        int top=subject?first.bottom+5:first.top;
        MoveWindow(GetDlgItem(h,BODY_INPUT),rect.left,top,rect.right-rect.left,rect.bottom-top,TRUE);
    }
}
INT_PTR CALLBACK composeProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto e=reinterpret_cast<Editor*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        SetWindowLongPtrW(h,DWLP_USER,l);
        e=reinterpret_cast<Editor*>(l);
        configureForm(h,*e);
        return TRUE;
    }
    if(!e)return FALSE;
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL) {
        if(!e->task.valid()) {
            Draft draft{text(h,SUBJECT_INPUT),text(h,BODY_INPUT),text(h,FILE_PATH_INPUT)};
            auto& drafts=draftsForCurrentAccount();
            auto key=draftKey(e->data);
            if(draft.title.empty() && draft.body.empty() && draft.path.empty() && e->data.value("action","")!="editFile")
                drafts.erase(key);
            else drafts[key]=std::move(draft);
            EndDialog(h,IDCANCEL);
        }
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK && !e->task.valid()) {
        auto q=e->data;
        auto action=q.value("action","");
        q.erase("context");
        q["title"]=readField(h,SUBJECT_INPUT);q["body"]=readField(h,BODY_INPUT);
        if(action=="createFile")q["path"]=readField(h,FILE_PATH_INPUT);
        if(q.value("op","")!="mutate")q["op"]="createIssue";
        q["confirmedId"]=accounts[selected].at("id");
        auto target=q.value("target",q.value("repo",""));
        if(action=="createFile")target+="\n"+q.value("path","");
        bool file=action=="createFile" || action=="editFile";
        if((file || action=="dispatch") && (q["title"]=="" || (file && q["path"]==""))) {
            MessageBoxW(h,file?L"请填写文件路径及提交说明":L"请填写分支或标签",L"信息不完整",MB_ICONINFORMATION);
            return TRUE;
        }
        std::string summary=file?(q["body"]==""?"将直接提交空文件":"将直接提交到当前分支"):q.value("body","").substr(0,500);
        auto confirm=wide("@"+accounts[selected].value("login","")+"  →  "+target+
            "\n确认"+q.value("label","发布 Issue")+"？\n"+q.value("title","")+"\n"+summary);
        if(MessageBoxW(h,confirm.c_str(),L"核对操作",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return TRUE;
        for(int id:{IDOK,IDCANCEL,SUBJECT_INPUT,BODY_INPUT,FILE_PATH_INPUT})enabled(h,id,false);
        e->task=request(accounts[selected],std::move(q));SetTimer(h,3,100,nullptr);
        return TRUE;
    }
    if(msg==WM_TIMER && e->task.valid() && e->task.wait_for(0s)==std::future_status::ready) {
        auto r=e->task.get();KillTimer(h,3);
        if(r.value("ok",false)) {
            draftsForCurrentAccount().erase(draftKey(e->data));
            if(r.contains("url"))detail(GetParent(h),r.value("url",""));
            if(r.contains("commit"))MessageBoxW(h,wide("提交成功 · "+r.value("commit","").substr(0,10)).c_str(),L"MyGitHub",MB_OK);
            EndDialog(h,IDOK);
        } else if(r.contains("completed")) {
            MessageBoxW(h,wide(r.value("error","")).c_str(),L"已停止批量处理",MB_ICONWARNING);
            EndDialog(h,IDOK);
        } else {
            for(int id:{IDOK,IDCANCEL,SUBJECT_INPUT,BODY_INPUT,FILE_PATH_INPUT})enabled(h,id,true);
            MessageBoxW(h,wide(r.value("error","")+"。若网络中断，请先确认结果。").c_str(),L"MyGitHub",MB_ICONWARNING);
        }
        return TRUE;
    }
    return FALSE;
}
