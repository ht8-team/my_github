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
std::string appendCredits(std::string message,const CoAuthors& people) {
    if(people.empty())return message;
    message.erase(std::remove(message.begin(),message.end(),'\r'),message.end());
    while(message.ends_with('\n'))message.pop_back();
    // Keep an existing trailer paragraph contiguous (including sign-offs).
    auto split=message.rfind("\n\n");
    bool trailers=split!=message.npos;
    for(size_t pos=split+2;trailers && pos<message.size();) {
        auto colon=message.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-",pos);
        if(colon==message.npos || colon==pos || message[colon]!=':'){trailers=false;break;}
        auto newline=message.find('\n',colon);
        if(newline==message.npos)break;
        pos=newline+1;
    }
    if(!trailers)message+='\n';
    for(auto& person:people)message+="\nCo-authored-by: "+toUtf8(person.identity());
    return message;
}

struct CreditForm {
    CoAuthors people;
    std::wstring body;
    CoAuthor fields(HWND h) const {
        return {trimCommitField(text(h,AUTHOR_NAME)),trimCommitField(text(h,AUTHOR_EMAIL))};
    }
    void validate(HWND h) const {
        auto person=fields(h);
        bool typing=!person.name.empty() || !person.email.empty();
        bool duplicate=person.valid() && (credited(body,person) ||
            std::any_of(people.begin(),people.end(),[&](const auto& item){return item.sameEmail(person.email);}));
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
INT_PTR CALLBACK creditProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<CreditForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<CreditForm*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        send(h,CREDIT_COUNT,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,AUTHOR_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"姓名");
        send(h,AUTHOR_EMAIL,EM_SETCUEBANNER,TRUE,(LPARAM)L"邮箱地址");
        send(h,CREDIT_LIST,LB_SETITEMHEIGHT,0,px(h,37));
        form->refresh(h,0);SetFocus(GetDlgItem(h,AUTHOR_NAME));return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM && w==CREDIT_LIST) {
        auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
        auto dc=item.hDC;auto r=item.rcItem;
        fill(dc,r,(item.itemState&ODS_SELECTED)?highlight:surface);
        if(item.itemID<form->people.size()) {
            auto& person=form->people[item.itemID];
            int mid=(r.top+r.bottom)/2;
            avatar(h,dc,px(h,8),mid-px(h,12),px(h,24),person.name);
            r.left+=px(h,40);r.right-=px(h,6);
            label(dc,{r.left,r.top,r.right,mid},person.name,compactBold,ink);
            label(dc,{r.left,mid,r.right,r.bottom},person.email,compactFont,muted);
        }
        return TRUE;
    }
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id==CREDIT_ADD || (id==IDOK && IsWindowEnabled(GetDlgItem(h,CREDIT_ADD)))) {
        if(!IsWindowEnabled(GetDlgItem(h,CREDIT_ADD)))return TRUE;
        form->people.push_back(form->fields(h));
        set(h,AUTHOR_NAME,L"");set(h,AUTHOR_EMAIL,L"");
        form->refresh(h,int(form->people.size())-1);SetFocus(GetDlgItem(h,AUTHOR_NAME));
    } else if(id==CREDIT_REMOVE) {
        auto i=int(send(h,CREDIT_LIST,LB_GETCURSEL));
        if(size_t(i)<form->people.size()) {
            form->people.erase(form->people.begin()+i);form->refresh(h,i);
        }
    } else if(id==IDOK || id==IDCANCEL) {
        if(id==IDCANCEL || IsWindowEnabled(GetDlgItem(h,IDOK)))EndDialog(h,id);
    } else if((id==CREDIT_LIST && HIWORD(w)==LBN_SELCHANGE) ||
              ((id==AUTHOR_NAME || id==AUTHOR_EMAIL) && HIWORD(w)==EN_CHANGE))form->validate(h);
    else return FALSE;
    return TRUE;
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
        set(h,AUTHOR_NAME,identity.name.empty()?L"尚未设置姓名":identity.name);
        set(h,AUTHOR_EMAIL,identity.email.empty()?L"确认提交时可填写邮箱":identity.email);
        set(h,COMMIT_SOURCE,identity.custom?L"来自 MyGitHub 的 Git 选项":L"使用仓库读取到的 Git 配置");
        set(h,COMMIT_PROFILE,selected<0?L"当前使用本地档案":L"当前账号    "+wide(display(accounts.at(selected))));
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
    if(msg==WM_COMMAND && (LOWORD(w)==IDCANCEL || LOWORD(w)==COMMIT_GIT_OPTIONS || LOWORD(w)==REPOSITORY_SETTINGS)) {
        EndDialog(h,LOWORD(w));return TRUE;
    }
    return FALSE;
}
