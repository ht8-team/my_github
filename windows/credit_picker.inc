// Only the repository directory is shared with @ completion. An explicit
// username lookup belongs to this edit and never populates the directory.
struct CreditPicker : CreditForm {
    CommitCompletion::Scope source=completion.scope();
    bool searching=false,waiting=false,failed=false;
    enum class Lookup { local,pending,found,missing,error };
    Lookup lookup=Lookup::local;
    std::future<Json> exact;
#ifdef MYGH_SCREEN_FIXTURE
    std::promise<Json> simulated;
    Json sent;
#endif
    std::vector<mygh::CommitHint> candidates,online;
    std::vector<size_t> matches;
    const auto& shown() const {return lookup==Lookup::local?candidates:online;}
    static std::wstring username(HWND h) {
        auto value=trimCommitField(text(h,QUERY));
        if(value.starts_with(L'@'))value.erase(0,1);
        return value;
    }
    void resetLookup() {
        matches.clear();lookup=Lookup::local;online.clear();
        // Retire the future outside the modal loop. Even editing back to
        // the same spelling must not revive the old response.
        if(exact.valid())jobs.push_back({0,std::move(exact)});
    }
    static void append(std::vector<mygh::CommitHint>& list,const mygh::CommitHint& user) {
        auto address=mygh::creditAddress(user);
        if(address.empty())return;
        CoAuthor person{trimCommitField(user.label),std::move(address)};
        if(!person.valid() || person.name.size()>100 || person.name==user.key ||
           mygh::patch_text::hasBidiControl(person.name))person.name.clear();
        list.push_back({user.key,std::move(person.name),false,user.userId});
    }
    bool available() const {
        return selected>=0 && !accounts.at(selected).contains("sshRepo") &&
            !source.repo.empty() && !source.path.empty() && source==completion.scope();
    }
    CoAuthor choice(HWND h) const {
        auto row=size_t(send(h,ITEMS,LB_GETCURSEL));
        if(row>=matches.size() || matches[row]>=shown().size())return {};
        const auto& user=shown().at(matches[row]);
        return {user.label.empty()?user.key:user.label,mygh::creditAddress(user)};
    }
    std::wstring creditLine(HWND h,const CoAuthor& person) const {
        RECT r{};GetClientRect(GetDlgItem(h,INFO),&r);
        auto dc=GetDC(h);
        auto line=person.identity();
        // The selected row already identifies the person. Keep the actual
        // address readable even when the full Git trailer would wrap.
        if(labelWidth(dc,line,smallFont)>r.right-px(h,4))line=person.email;
        bool wrap=labelWidth(dc,line,smallFont)>r.right-px(h,4);
        ReleaseDC(h,dc);
        if(wrap)return line.insert(line.find(L'@'),L"\r\n");
        return line+L"\r\n请先征得同意，并核对 GitHub 隐私邮箱。";
    }
    void preview(HWND h) const {
        auto person=choice(h);
        bool duplicate=alreadyAdded(person);
        enabled(h,IDOK,person.valid() && !duplicate && available());
        set(h,INFO,duplicate?L"此邮箱已在共同作者列表或提交说明中。":
            person.valid()?creditLine(h,person):
            lookup==Lookup::pending?L"查找完成后，请核对用户名和隐私邮箱。":
            L"输入完整用户名后点「在线查找」。\r\n仅向 GitHub 发送用户名，也可返回手动填写。");
    }
    void filter(HWND h) {
        auto query=username(h);
        matches=mygh::rankCommitHints(shown(),query);
        bool known=!matches.empty() && CompareStringOrdinal(shown()[matches.front()].key.c_str(),-1,
            query.c_str(),-1,TRUE)==CSTR_EQUAL;
        enabled(h,CREDIT_LOOKUP,!exact.valid() && !known && mygh::validGitHubLogin(query));
        send(h,ITEMS,LB_RESETCONTENT);
        for(auto index:matches) {
            auto& item=shown().at(index);
            auto value=L"@"+item.key+L"    "+item.label;
            send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)value.c_str());
        }
        if(!matches.empty())send(h,ITEMS,LB_SETCURSEL,0);
        set(h,OPT_EMPTY,lookup==Lookup::pending?L"正在 GitHub 上查找用户…":
            lookup==Lookup::missing?L"未找到其他用户，请核对用户名。":
            lookup==Lookup::error?L"在线查找失败，请稍后重试。":
            waiting?L"正在读取可提及的用户…":failed?L"读取失败，请刷新或返回手动填写。":
            candidates.empty()?L"没有可用的共同作者":L"没有匹配的用户");
        ShowWindow(GetDlgItem(h,ITEMS),matches.empty()?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),matches.empty()?SW_SHOWNA:SW_HIDE);
        enabled(h,CREDIT_RELOAD,!waiting);
        preview(h);
        InvalidateRect(h,nullptr,TRUE);
    }
    void findOnline(HWND h) {
        if(!IsWindowEnabled(GetDlgItem(h,CREDIT_LOOKUP)) || exact.valid())return;
        auto login=username(h);
        if(!mygh::validGitHubLogin(login))return;
        SetFocus(GetDlgItem(h,QUERY));
        if(jobs.size()>=6){lookup=Lookup::error;filter(h);return;}
        Json q={{"op","commitCoauthor"},{"username",toUtf8(login)}};
#ifdef MYGH_SCREEN_FIXTURE
        sent=q;simulated=std::promise<Json>{};exact=simulated.get_future();
#else
        exact=request(accounts.at(selected),std::move(q));
#endif
        lookup=Lookup::pending;filter(h);
    }
    void poll(HWND h) {
        if(!available()){KillTimer(h,7);EndDialog(h,IDCANCEL);return;}
        if(exact.valid() && exact.wait_for(0s)==std::future_status::ready) {
            auto result=exact.get();
            lookup=Lookup::error;
            if(result.value("ok",false)) {
                const auto& rows=result.at("items");
                if(rows.empty())lookup=Lookup::missing;
                else {
                    const auto& user=rows.at(0);
                    append(online,{wide(user.value("key","")),wide(user.value("label","")),
                        false,wide(user.value("userId",""))});
                    if(!online.empty())lookup=Lookup::found;
                }
            }
            filter(h);
        }
        if(!waiting)return;
        auto& directory=completion.mentions;
        directory.poll(source);
        if(directory.task.valid())return;
        if(directory.loaded!=source || directory.expires<=GetTickCount64()) {
            directory.start(source,true);
            return;
        }
        waiting=false;failed=directory.failed;
        for(auto& user:directory.entries)append(candidates,user);
        if(lookup==Lookup::local)filter(h);
        else enabled(h,CREDIT_RELOAD,true);
    }
    void load(HWND h,bool reload) {
        if(!available())return;
        resetLookup();
        auto& directory=completion.mentions;
        if(reload && !directory.task.valid())directory.clear();
        candidates.clear();failed=false;waiting=true;
        poll(h);
        if(waiting)filter(h);
    }
    void toggle(HWND h,bool open) {
        searching=open;
        for(int id:{CREDIT_COUNT,CREDIT_REMOVE,CREDIT_FIND,AUTHOR_NAME,AUTHOR_EMAIL,CREDIT_ADD})
            ShowWindow(GetDlgItem(h,id),open?SW_HIDE:SW_SHOWNA);
        for(int id:{QUERY,CREDIT_SOURCE,CREDIT_RELOAD,CREDIT_LOOKUP})
            ShowWindow(GetDlgItem(h,id),open?SW_SHOWNA:SW_HIDE);
        set(h,IDOK,open?L"添加":L"完成");set(h,IDCANCEL,open?L"返回":L"取消");
        if(open) {
            for(int id:{CREDIT_LIST,CREDIT_EMPTY})ShowWindow(GetDlgItem(h,id),SW_HIDE);
            set(h,CREDIT_SOURCE,L"选择共同作者    ·    "+wide(source.repo));
            set(h,QUERY,L"");
            SetFocus(GetDlgItem(h,QUERY));
            if(!SetTimer(h,7,100,nullptr)){toggle(h,false);return;}
            load(h,false);
        } else {
            KillTimer(h,7);waiting=false;resetLookup();
            for(int id:{ITEMS,OPT_EMPTY})ShowWindow(GetDlgItem(h,id),SW_HIDE);
            refresh(h,int(people.size())-1);SetFocus(GetDlgItem(h,AUTHOR_NAME));
        }
        InvalidateRect(h,nullptr,TRUE);
    }
    bool command(HWND h,int id,int code) {
        if(!available())return true;
        if(id==IDCANCEL)toggle(h,false);
        else if(id==CREDIT_RELOAD && !waiting){SetFocus(GetDlgItem(h,QUERY));load(h,true);}
        else if(id==CREDIT_LOOKUP && code==BN_CLICKED)findOnline(h);
        else if(id==QUERY && code==EN_CHANGE){resetLookup();filter(h);}
        else if(id==ITEMS && code==LBN_SELCHANGE)preview(h);
        else if(id==IDOK || (id==ITEMS && code==LBN_DBLCLK)) {
            auto person=choice(h);
            if(person.valid() && !alreadyAdded(person)) {
                people.push_back(std::move(person));
                toggle(h,false);
            }
        } else return false;
        return true;
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        auto r=d.rcItem;auto dc=d.hDC;
        bool on=d.itemState&ODS_SELECTED;
        fill(dc,r,on?blue:surface);
        if(d.itemID>=matches.size() || matches[d.itemID]>=shown().size())return;
        auto& user=shown().at(matches[d.itemID]);
        int size=px(h,20);
        avatar(h,dc,px(h,8),(r.top+r.bottom-size)/2,size,user.key);
        r.left+=px(h,35);r.right-=px(h,8);
        auto login=L"@"+user.key;
        label(dc,r,login,compactBold,on?white:ink);
        r.left+=labelWidth(dc,login,compactBold)+px(h,10);
        if(r.left<r.right)label(dc,r,user.label,compactFont,on?white:muted);
    }
};

LRESULT CALLBACK creditKeys(HWND edit,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if((w==VK_DOWN || w==VK_UP) && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN)) {
        if(msg==WM_GETDLGCODE)return DefSubclassProc(edit,msg,w,l)|DLGC_WANTARROWS;
        auto h=GetParent(edit);
        int n=int(send(h,ITEMS,LB_GETCOUNT)),row=int(send(h,ITEMS,LB_GETCURSEL));
        if(n>0) {
            send(h,ITEMS,LB_SETCURSEL,(row+(w==VK_DOWN?1:n-1))%n);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),(LPARAM)GetDlgItem(h,ITEMS));
        }
        return 0;
    }
    return DefSubclassProc(edit,msg,w,l);
}

INT_PTR CALLBACK creditProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<CreditPicker*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<CreditPicker*>(l);SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        ShowWindow(GetDlgItem(h,CREDIT_FIND),form->available()?SW_SHOWNA:SW_HIDE);
        send(h,CREDIT_SOURCE,WM_SETFONT,(WPARAM)compactBold,TRUE);
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"按用户名或姓名筛选");
        send(h,QUERY,EM_SETLIMITTEXT,100);
        SetWindowSubclass(GetDlgItem(h,QUERY),creditKeys,3,0);
        RECT list{};GetClientRect(GetDlgItem(h,ITEMS),&list);
        send(h,ITEMS,LB_SETITEMHEIGHT,0,std::max<int>(px(h,28),list.bottom/3));
        send(h,CREDIT_COUNT,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,AUTHOR_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"姓名");
        send(h,AUTHOR_EMAIL,EM_SETCUEBANNER,TRUE,(LPARAM)L"邮箱地址");
        send(h,CREDIT_LIST,LB_SETITEMHEIGHT,0,px(h,37));
        form->refresh(h,0);SetFocus(GetDlgItem(h,AUTHOR_NAME));return FALSE;
    }
    if(!form)return FALSE;
    if(msg==WM_DESTROY){form->resetLookup();return FALSE;}
    if(msg==WM_TIMER && w==7 && form->searching){form->poll(h);return TRUE;}
    if(msg==WM_DRAWITEM && w==ITEMS) {
        form->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
    }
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
    if(form->searching)return form->command(h,id,HIWORD(w));
    if(id==CREDIT_FIND && form->available() && IsWindowEnabled(GetDlgItem(h,CREDIT_FIND))) {
        form->toggle(h,true);return TRUE;
    }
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

bool editCredits(HWND h,CoAuthors& people) {
    auto key=desktop.draftKey;
    CreditPicker form{{people,text(h,LOCAL_BODY)}};
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(CREDIT_DIALOG),h,creditProc,(LPARAM)&form)!=IDOK ||
       form.source!=completion.scope() || desktop.draftKey!=key || form.body!=text(h,LOCAL_BODY))return false;
    people=std::move(form.people);
    return true;
}
