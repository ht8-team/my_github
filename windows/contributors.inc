// The dialog owns a snapshot. Background pagination must not invalidate
// identity strings while the user is inspecting or copying a selection.
struct Contributors {
    std::vector<Json> people;
    std::vector<size_t> visible;
    std::wstring title;
    bool partial=false,web=false;
    explicit Contributors(int index) {
        bool group=localView.commits.contains(index);
        title=group?L"已选 "+displayCount(localView.commits.rows.size())+L" 个提交":
            wide(rows.at(index).value("sha","").substr(0,8))+L"    ·    "+wide(rows.at(index).value("title",""));
        std::map<std::pair<std::string,std::string>,size_t> seen;
        auto collect=[&](const Json& row) {
            partial|=row.value("partialPeople",false);
            web|=row.value("webCommitter",false);
            for(const auto& person:commitPeople(row)) {
                auto key=std::make_pair(person.value("name",""),person.value("email",""));
                auto it=seen.find(key);
                if(it==seen.end()) {
                    if(people.size()>=1024){partial=true;continue;}
                    seen.emplace(std::move(key),people.size());
                    people.push_back(person);
                    people.back()["count"]=1;
                } else {
                    auto& current=people.at(it->second);
                    for(auto role:{"author","coauthor","committer"})if(person.value(role,false))current[role]=true;
                    current["count"]=current.value("count",0)+1;
                }
            }
        };
        if(group)for(int i:localView.commits.rows)collect(rows.at(i));
        else collect(rows.at(index));
    }
    const Json* current(HWND h) const {
        size_t i=size_t(send(h,ITEMS,LB_GETCURSEL));
        return i<visible.size()?&people.at(visible[i]):nullptr;
    }
    void select(HWND h) const {
        auto person=current(h);
        set(h,PEOPLE_IDENTITY,person?personIdentity(*person):L"");
        send(h,PEOPLE_IDENTITY,EM_SETSEL,0,0);
        enabled(h,PEOPLE_EMAIL,person && !person->value("email","").empty());
        enabled(h,PEOPLE_COPY,person && !personIdentity(*person).empty());
        set(h,INFO,partial?L"仅显示部分署名，请核对原始提交。":!person?L"没有匹配的署名。":
            web?L"GitHub 网页提交者未单独计入人数。":L"署名来自本地 Git 记录，未验证账号身份。");
    }
    void filter(HWND h) {
        auto query=trimCommitField(text(h,QUERY));
        send(h,ITEMS,WM_SETREDRAW,FALSE);
        send(h,ITEMS,LB_RESETCONTENT);
        visible.clear();
        for(size_t i=0;i<people.size();++i) {
            auto label=personIdentity(people[i])+L"    "+personRole(people[i]);
            if(!query.empty() && FindStringOrdinal(FIND_FROMSTART,label.c_str(),int(label.size()),
                query.c_str(),int(query.size()),TRUE)<0)continue;
            if(send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)label.c_str())>=0)visible.push_back(i);
        }
        if(!visible.empty())send(h,ITEMS,LB_SETCURSEL,0);
        send(h,ITEMS,WM_SETREDRAW,TRUE);
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,TRUE);
        set(h,HEADING,L"提交署名    ·    "+displayCount(visible.size())+
            (query.empty()?std::wstring():L" / "+displayCount(people.size()))+(partial?L"+ 人":L" 人"));
        select(h);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& item) const {
        auto dc=item.hDC;
        auto r=item.rcItem;
        auto u=[&](int n){return px(h,n);};
        bool active=item.itemState&ODS_SELECTED;
        auto bg=active?highlight:surface;
        fill(dc,r,bg);
        if(item.itemID>=visible.size())return;
        const auto& person=people.at(visible[item.itemID]);
        int mid=(r.top+r.bottom)/2;
        if(active)fill(dc,{r.left,r.top,r.left+u(3),r.bottom},blue);
        personAvatar(h,dc,u(11),mid-u(13),u(26),person,bg);
        auto role=personRole(person);
        if(person.value("count",0)>1)role+=L"    "+displayCount(person.value("count",0))+L" 次";
        int edge=r.right-u(10)-labelWidth(dc,role,smallFont);
        label(dc,{u(48),r.top+u(4),edge-u(7),mid},personName(person),compactBold,ink);
        label(dc,{edge,r.top+u(4),r.right-u(9),mid},role,smallFont,active?accent:muted,DT_RIGHT);
        label(dc,{u(48),mid,r.right-u(9),r.bottom-u(4)},wide(person.value("email","")),compactFont,muted);
        if(item.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
    }
    static INT_PTR CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto self=reinterpret_cast<Contributors*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_MEASUREITEM && w==ITEMS) {
            reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(h,48);return TRUE;
        }
        if(msg==WM_INITDIALOG) {
            self=reinterpret_cast<Contributors*>(l);
            SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            for(int id:{INFO,ROUTE_TITLE})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
            set(h,ROUTE_TITLE,self->title);
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"筛选姓名、邮箱或角色");
            send(h,QUERY,EM_SETLIMITTEXT,256);
            self->filter(h);SetFocus(GetDlgItem(h,QUERY));return FALSE;
        }
        if(!self)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=ITEMS)return repositoryDivider(w,l);
            self->draw(h,*reinterpret_cast<const DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg!=WM_COMMAND)return FALSE;
        auto id=LOWORD(w);
        if(id==IDCANCEL || id==IDOK){EndDialog(h,IDCANCEL);return TRUE;}
        if(id==QUERY && HIWORD(w)==EN_CHANGE){self->filter(h);return TRUE;}
        if(id==ITEMS && HIWORD(w)==LBN_SELCHANGE){self->select(h);return TRUE;}
        if(id==PEOPLE_COPY || id==PEOPLE_EMAIL) {
            auto person=self->current(h);
            if(!person || !IsWindowEnabled(GetDlgItem(h,id)))return TRUE;
            auto value=id==PEOPLE_EMAIL?wide(person->value("email","")):personIdentity(*person);
            set(h,INFO,Reader::copyUnicode(h,value)?(id==PEOPLE_EMAIL?L"已复制邮箱":L"已复制姓名和邮箱"):L"无法写入剪贴板，请重试。");
            return TRUE;
        }
        return FALSE;
    }
};
void showContributors(HWND h,int index) {
    if(!localMode || !localLog || desktop.busy() || size_t(index)>=rows.size())return;
    listTips.clear();
    Contributors form(index);
    DialogBoxParamW(app,MAKEINTRESOURCEW(PEOPLE_DIALOG),h,Contributors::window,(LPARAM)&form);
}
