// Suggestions are derived from the complete selection, including filtered
// files. They never become typed text or a draft for another branch.
std::wstring fileSummary(const Json& row) {
    auto path=row.value("path","");
    auto name=wide(path.substr(path.find_last_of('/')+1));
    if(name.empty() || std::any_of(name.begin(),name.end(),[](wchar_t c){return c<32 || c==127;}))return {};
    auto kind=row.value("kind","");
    return (kind=="新增"?L"创建 ":kind=="删除"?L"删除 ":L"更新 ")+name;
}

struct CoAuthor {
    std::wstring name,email;
    bool operator==(const CoAuthor&) const=default;
    std::wstring identity() const {return name+L" <"+email+L">";}
    bool sameEmail(const std::wstring& other) const {
        return CompareStringOrdinal(email.c_str(),-1,other.c_str(),-1,TRUE)==CSTR_EQUAL;
    }
    bool valid() const {
        auto clean=[](const std::wstring& value) {
            return !value.empty() && std::none_of(value.begin(),value.end(),[](wchar_t c){
                return c<32 || c==127 || c=='<' || c=='>' || c==0x2028 || c==0x2029;
            });
        };
        auto at=email.find(L'@');
        return clean(name) && clean(email) && at!=email.npos && at>0 && at+1<email.size() &&
            at==email.rfind(L'@') && std::none_of(email.begin(),email.end(),[](wchar_t c){return iswspace(c);});
    }
};
using CoAuthors=std::vector<CoAuthor>;
struct CommitDraft {
    std::wstring title,body;
    CoAuthors people;
    bool empty() const {return title.empty() && body.empty() && people.empty();}
    bool operator==(const CommitDraft&) const=default;
};
std::wstring trimCommitField(std::wstring value) {
    auto first=value.find_first_not_of(L" \t\r\n　");
    return first==value.npos?L"":value.substr(first,value.find_last_not_of(L" \t\r\n　")-first+1);
}
// Handwritten co-author lines stay in the description, including on amend.
// Match the trailer name and email without changing the original spelling.
bool credited(const std::wstring& body,const CoAuthor& person) {
    constexpr std::wstring_view key=L"Co-authored-by:";
    for(size_t pos=0;pos<body.size();) {
        auto end=body.find(L'\n',pos);
        auto line=trimCommitField(body.substr(pos,end-pos));
        auto start=line.rfind(L'<');
        if(start!=line.npos && start>=key.size() && line.ends_with(L'>') &&
           _wcsnicmp(line.c_str(),key.data(),key.size())==0 &&
           person.sameEmail(trimCommitField(line.substr(start+1,line.size()-start-2))))return true;
        if(end==body.npos)break;
        pos=end+1;
    }
    return false;
}
std::string appendCredits(std::string message,const CoAuthors& people,const CoAuthor* signOff=nullptr) {
    if(people.empty() && !signOff)return message;
    message.erase(std::remove(message.begin(),message.end(),'\r'),message.end());
    while(message.ends_with('\n'))message.pop_back();
    // Keep an existing trailer paragraph contiguous (including sign-offs).
    auto split=message.rfind("\n\n");
    bool trailers=split!=message.npos,alreadySigned=false;
    auto identity=signOff?toUtf8(signOff->identity()):std::string{};
    for(size_t pos=split+2;trailers && pos<message.size();) {
        auto colon=message.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-",pos);
        if(colon==message.npos || colon==pos || message[colon]!=':'){trailers=false;break;}
        auto newline=message.find('\n',colon);
        if(signOff && colon-pos==13 && !_strnicmp(message.data()+pos,"Signed-off-by",13)) {
            auto value=message.substr(colon+1,newline==message.npos?message.npos:newline-colon-1);
            if(trimCommitField(wide(value))==signOff->identity())alreadySigned=true;
        }
        if(newline==message.npos)break;
        pos=newline+1;
    }
    if(!trailers)message+='\n';
    for(auto& person:people)message+="\nCo-authored-by: "+toUtf8(person.identity());
    if(signOff && !(trailers && alreadySigned))message+="\nSigned-off-by: "+identity;
    return message;
}

HMENU commitOptionsMenu(bool available=false,bool checked=false) {
    auto menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING|(checked?MF_CHECKED:0)|(available?0:MF_GRAYED),COMMIT_PUSH,L"提交后推送(&P)");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|(localView.signOff?MF_CHECKED:0),COMMIT_SIGN_OFF,L"追加 Signed-off-by 署名(&S)");
    AppendMenuW(menu,MF_STRING|(localView.allowEmpty?MF_CHECKED:0)|
        (localView.amendSha.empty()?0:MF_GRAYED),COMMIT_ALLOW_EMPTY,L"允许空提交（仅本次）(&E)");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|(preferences.commitSpelling?MF_CHECKED:0),COMMIT_SPELLING,L"检查英文拼写(&K)");
    AppendMenuW(menu,MF_STRING,COMMIT_DICTIONARY,L"管理提交词典…");
    return menu;
}

struct CreditForm {
    CoAuthors people;
    std::wstring body;
    CoAuthor fields(HWND h) const {
        return {trimCommitField(text(h,AUTHOR_NAME)),trimCommitField(text(h,AUTHOR_EMAIL))};
    }
    bool alreadyAdded(const CoAuthor& person) const {
        return person.valid() && (credited(body,person) ||
            std::any_of(people.begin(),people.end(),[&](const auto& item){return item.sameEmail(person.email);}));
    }
    void validate(HWND h) const {
        auto person=fields(h);
        bool typing=!person.name.empty() || !person.email.empty();
        bool duplicate=alreadyAdded(person);
        enabled(h,CREDIT_FIND,!typing);
        enabled(h,CREDIT_ADD,person.valid() && !duplicate);
        enabled(h,CREDIT_REMOVE,send(h,CREDIT_LIST,LB_GETCURSEL)!=LB_ERR);
        enabled(h,IDOK,!typing);
        set(h,INFO,duplicate?L"此邮箱已在共同作者列表或提交说明中。":
            !typing?L"姓名和邮箱会写入 Git 历史。只添加同意署名的人。":
            person.valid()?L"点「添加」将此人加入列表，再点「完成」。":L"请填写姓名和有效的邮箱地址。");
    }
    void refresh(HWND h,int index) const {
        send(h,CREDIT_LIST,LB_RESETCONTENT);
        for(auto& person:people)send(h,CREDIT_LIST,LB_ADDSTRING,0,(LPARAM)person.identity().c_str());
        if(!people.empty())send(h,CREDIT_LIST,LB_SETCURSEL,std::clamp(index,0,int(people.size())-1));
        set(h,CREDIT_COUNT,L"共同作者    "+std::to_wstring(people.size()));
        ShowWindow(GetDlgItem(h,CREDIT_EMPTY),people.empty()?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,CREDIT_LIST),people.empty()?SW_HIDE:SW_SHOWNA);
        validate(h);
    }
};
bool editCredits(HWND h,CoAuthors& people);

// Only public fields belonging to the intended author. The account used
// for a network test in Preferences is independent of this selection.
mygh::CommitHint commitUser(int index) {
    if(size_t(index)>=accounts.size())return {};
    const auto& account=accounts.at(index);
    if(account.contains("sshRepo"))return {};
    return {wide(account.value("login","")),{},false,wide(account.value("id",""))};
}
mygh::CommitHint currentCommitUser() {return commitUser(selected);}
std::wstring emailWarningText(const mygh::CommitHint& user,const std::wstring& email,bool editingProfile=false) {
    switch(mygh::creditConflict(user,trimCommitField(email))) {
        case mygh::EmailConflict::differentId:return editingProfile?L"隐私邮箱的用户 ID 与此档案不同":L"隐私邮箱的用户 ID 与当前账号不同";
        case mygh::EmailConflict::differentLogin:return editingProfile?L"旧式隐私邮箱的用户名与此档案不同":L"旧式隐私邮箱的用户名与当前账号不同";
        default:return {};
    }
}
void showCommitAddress(HWND h,bool options=false,bool gitPage=true) {
    auto user=currentCommitUser();
    auto suggestion=mygh::creditAddress(user);
    bool visible=gitPage && !suggestion.empty();
    bool custom=!options || IsDlgButtonChecked(h,OPT_CUSTOM)==BST_CHECKED;
    auto email=text(h,AUTHOR_EMAIL);
    auto warning=custom?emailWarningText(user,email):std::wstring{};
    if(!options && !warning.empty())warning+=L"    ·    @"+user.key;
    set(h,COMMIT_EMAIL_WARNING,warning);
    ShowWindow(GetDlgItem(h,COMMIT_EMAIL_WARNING),visible && !warning.empty()?SW_SHOWNA:SW_HIDE);
    ShowWindow(GetDlgItem(h,COMMIT_NOREPLY),visible?SW_SHOWNA:SW_HIDE);
    enabled(h,COMMIT_NOREPLY,visible && (!custom || suggestion!=email));
    if(!options) {
        set(h,COMMIT_EMAIL_HINT,L"仅限本次提交    ·    @"+user.key);
        ShowWindow(GetDlgItem(h,COMMIT_EMAIL_HINT),visible && warning.empty()?SW_SHOWNA:SW_HIDE);
    }
}
void fillCommitAddress(HWND h,bool options,const mygh::CommitHint& user=currentCommitUser()) {
    auto address=mygh::creditAddress(user);
    if(address.empty() || !IsWindowVisible(GetDlgItem(h,COMMIT_NOREPLY)))return;
    if(options) {
        CheckDlgButton(h,OPT_CUSTOM,BST_CHECKED);
        enabled(h,AUTHOR_NAME,true);enabled(h,AUTHOR_EMAIL,true);
        if(trimCommitField(text(h,AUTHOR_NAME)).empty())set(h,AUTHOR_NAME,user.key);
    }
    auto edit=GetDlgItem(h,AUTHOR_EMAIL);
    SetFocus(edit);
    SendMessageW(edit,EM_SETSEL,0,-1);
    SendMessageW(edit,EM_REPLACESEL,TRUE,LPARAM(address.c_str()));
    SendMessageW(edit,EM_SETSEL,0,0);
    SendMessageW(edit,EM_SCROLLCARET,0,0);
}

// The effective Git identity is separate from the account used for network
// requests. Keep the draft intact while inspecting it or opening Git options.
struct CommitIdentity {
    std::wstring name,email;
    bool custom,amend;
};
INT_PTR CALLBACK identityProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        auto& identity=*reinterpret_cast<const CommitIdentity*>(l);
        styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,AUTHOR_NAME,WM_SETFONT,(WPARAM)compactBold,TRUE);
        for(int id:{COMMIT_SOURCE,COMMIT_PROFILE})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,HEADING,identity.amend?L"本次提交者 · 保留原作者":L"提交身份");
        auto warning=emailWarningText(currentCommitUser(),identity.email);
        if(!warning.empty()) {
            ShowWindow(GetDlgItem(h,HEADING),SW_HIDE);
            set(h,COMMIT_EMAIL_WARNING,warning);
            send(h,COMMIT_EMAIL_WARNING,WM_SETFONT,(WPARAM)compactBold,TRUE);
            ShowWindow(GetDlgItem(h,COMMIT_EMAIL_WARNING),SW_SHOWNA);
            set(h,COMMIT_GIT_OPTIONS,L"修改邮箱…");
        }
        set(h,AUTHOR_NAME,identity.name.empty()?L"尚未设置姓名":identity.name);
        set(h,AUTHOR_EMAIL,identity.email.empty()?L"确认提交时可填写邮箱":identity.email);
        auto source=identity.custom?L"来自 MyGitHub 的 Git 选项":L"使用仓库读取到的 Git 配置";
        set(h,COMMIT_SOURCE,identity.amend && !warning.empty()?std::wstring(L"保留原作者    ·    ")+source:source);
        set(h,COMMIT_PROFILE,selected<0?L"当前使用本地档案":L"当前账号    "+profileTitle(selected)+L"    ·    "+routeName(accounts.at(selected)));
        enabled(h,REPO_ACCOUNT,!accounts.empty() && !identity.amend && !localView.merging());
        RECT anchor{},box{};
        GetWindowRect(GetDlgItem(GetParent(h),COMMIT_IDENTITY),&anchor);
        GetWindowRect(h,&box);
        MONITORINFO monitor{sizeof monitor};
        if(GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&monitor)) {
            auto work=monitor.rcWork;
            int width=box.right-box.left,height=box.bottom-box.top,gap=px(h,6);
            int x=std::max<LONG>(work.left,std::min(anchor.left,work.right-width));
            int y=anchor.top-height-gap;
            if(y<work.top)y=anchor.bottom+gap;
            y=std::clamp<int>(y,work.top,std::max(work.top,work.bottom-height));
            SetWindowPos(h,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
        SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
    }
    if(msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE && IsWindowVisible(h)){EndDialog(h,IDCANCEL);return TRUE;}
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg==WM_COMMAND && (LOWORD(w)==IDCANCEL || LOWORD(w)==COMMIT_GIT_OPTIONS || LOWORD(w)==REPO_ACCOUNT || LOWORD(w)==REPOSITORY_SETTINGS)) {
        EndDialog(h,LOWORD(w));return TRUE;
    }
    return FALSE;
}
