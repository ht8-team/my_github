// Keep the clicked row's summary and the original patch order independent.
std::string squashDraft(const Json& plan) {
    auto message=plan.value("message","");
    CoAuthors credits;
    auto& people=plan.at("authors");
    auto body=commitText(message);
    for(auto& identity:people) {
        CoAuthor person{wide(identity.value("name","")),wide(identity.value("email",""))};
        if(person.valid() && !person.sameEmail(wide(people.front().value("email",""))) &&
           !credited(body,person) && std::none_of(credits.begin(),credits.end(),[&](auto& item){return person.sameEmail(item.email);}))
            credits.push_back(std::move(person));
    }
    return appendCredits(message,credits);
}
INT_PTR CALLBACK squashProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto q=reinterpret_cast<Json*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        q=reinterpret_cast<Json*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        auto count=std::to_wstring(q->at("selection").size());
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{ROUTE_TITLE,MERGE_NOTE,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,HEADING,L"将 "+count+L" 个提交压缩为一个");
        auto route=wide(q->at("version").value("branch",""))+L"    ·    压缩到 "+wide(q->value("onto","").substr(0,8));
        if(auto n=q->value("retained",0))route+=L"    ·    另外保留 "+std::to_wstring(n)+L" 个提交";
        if(auto n=q->value("resolved",0))route+=L"    ·    已解决 "+std::to_wstring(n)+L" 个冲突";
        set(h,ROUTE_TITLE,route);
        set(h,MERGE_NOTE,L"保留最早提交的作者    "+wide(q->value("originalAuthor","")));
        set(h,AUTHOR_NAME,wide(q->value("author","")));set(h,AUTHOR_EMAIL,wide(q->value("email","")));
        send(h,AUTHOR_EMAIL,EM_SETCUEBANNER,TRUE,(LPARAM)L"提交邮箱");
        send(h,BODY_INPUT,EM_SETLIMITTEXT,1024*1024);
        send(h,SUBJECT_INPUT,EM_SETLIMITTEXT,1024*1024);
        auto raw=q->value("message","");
        raw.erase(std::remove(raw.begin(),raw.end(),'\r'),raw.end());
        auto split=raw.find('\n');
        auto title=wide(raw.substr(0,split));
        auto body=split==raw.npos?std::wstring():commitText(raw.substr(split+1+(raw.substr(split,2)=="\n\n")));
        set(h,SUBJECT_INPUT,title);set(h,BODY_INPUT,body);updateBodyScroll(h,BODY_INPUT);
        set(h,IDOK,L"压缩 "+count+L" 个提交");
        if(text(h,SUBJECT_INPUT)!=title || text(h,BODY_INPUT)!=body) {
            set(h,INFO,L"无法完整显示提交说明，请取消操作。");enabled(h,IDOK,false);
        } else set(h,INFO,L"将改写本地历史，文件和暂存区保持不变。不会推送。\r\n原分支位置保存在 ORIG_HEAD，可在最新提交的菜单中撤销。");
        SetFocus(GetDlgItem(h,SUBJECT_INPUT));send(h,SUBJECT_INPUT,EM_SETSEL,0,-1);return FALSE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==BODY_INPUT && HIWORD(w)==EN_CHANGE)updateBodyScroll(h,BODY_INPUT);
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg!=WM_COMMAND || !q)return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK || !IsWindowEnabled(GetDlgItem(h,IDOK)))return FALSE;
    auto title=trimCommitField(text(h,SUBJECT_INPUT));
    CoAuthor identity{trimCommitField(text(h,AUTHOR_NAME)),trimCommitField(text(h,AUTHOR_EMAIL))};
    if(title.empty() || !identity.valid()){
        set(h,INFO,L"请填写提交摘要、提交者姓名和有效邮箱。");return TRUE;
    }
    auto body=readField(h,BODY_INPUT);
    body.erase(std::remove(body.begin(),body.end(),'\r'),body.end());
    (*q)["message"]=toUtf8(title)+(body.empty()?"":"\n\n"+body);
    (*q)["author"]=toUtf8(identity.name);(*q)["email"]=toUtf8(identity.email);
    (*q)["op"]="squash";(*q)["confirmed"]=true;
    EndDialog(h,IDOK);return TRUE;
}
