// Keep only public profile data and author fields in the editor. "Done"
// merges into the parent draft. Only the outer Save writes preferences.
struct CommitProfiles {
    struct Entry {
        int index;
        std::string id;
        std::wstring title,group;
        mygh::CommitHint user;
        CoAuthor original,value;
        bool custom;
        CoAuthor author() const {
            return custom?CoAuthor{trimCommitField(value.name),trimCommitField(value.email)}:CoAuthor{};
        }
        bool changed() const {
            if(!custom)return !original.email.empty();
            return original.email.empty() || (value!=original && author()!=original);
        }
        bool invalid() const {return custom && changed() && !author().valid();}
        void restore(){value=original;custom=!original.email.empty();}
    };
    prefs::Settings& draft;
    std::vector<Entry> entries;
    std::vector<size_t> visible;
    size_t choice=0;
    bool loading=false;
    explicit CommitProfiles(prefs::Settings& settings,int initial):draft(settings) {
        auto add=[&](int index) {
            auto id=profileId(index);
            auto git=draft.forAccount(id);
            CoAuthor value{wide(git.name),wide(git.email)};
            if(index==initial)choice=entries.size();
            entries.push_back({index,id,profileTitle(index),index<0?L"":wide(accounts.at(index).value("group","")),
                commitUser(index),value,value,git.custom()});
        };
        for(int i=0;i<int(accounts.size());++i)add(i);
        add(-1);
    }
    size_t issue() const {
        for(size_t i=0;i<entries.size();++i)if(entries[i].invalid())return i;
        return entries.size();
    }
    void refresh(HWND h) const {
        auto count=std::count_if(entries.begin(),entries.end(),[](const auto& e){return e.changed();});
        bool invalid=issue()!=entries.size();
        set(h,PROFILE_COUNT,std::to_wstring(visible.size())+L" / "+std::to_wstring(entries.size())+
            L" 个档案    ·    已修改 "+std::to_wstring(count)+L" 项");
        set(h,INFO,invalid?L"有未完成的提交身份":L"回到选项后点「保存」生效");
        ShowWindow(GetDlgItem(h,PROFILE_ISSUE),invalid?SW_SHOWNA:SW_HIDE);
        enabled(h,IDOK,!invalid);
        auto row=choice<entries.size()?&entries[choice]:nullptr;
        bool custom=row && row->custom;
        enabled(h,OPT_CUSTOM,row!=nullptr);
        enabled(h,PROFILE_RESET,row && (row->changed() || row->value!=row->original));
        for(int id:{AUTHOR_NAME,AUTHOR_EMAIL})enabled(h,id,custom);
        auto suggestion=row?mygh::creditAddress(row->user):std::wstring{};
        ShowWindow(GetDlgItem(h,COMMIT_NOREPLY),suggestion.empty()?SW_HIDE:SW_SHOWNA);
        enabled(h,COMMIT_NOREPLY,row && (!custom || suggestion!=row->value.email));
        std::wstring warning,source,preview;
        if(custom) {
            auto author=row->author();
            if(row->invalid())warning=L"请填写有效的姓名和邮箱";
            else {
                warning=emailWarningText(row->user,author.email,true);
                preview=author.identity();
            }
            source=L"档案署名    ·    优先于仓库 Git 配置";
        } else if(row) {
            source=L"跟随 Git 配置    ·    各仓库可不同";
            if(localMode && !desktop.gitAuthor.empty() && !desktop.gitEmail.empty()) {
                source=L"跟随 Git 配置    ·    以下仅为当前仓库示例";
                preview=CoAuthor{wide(desktop.gitAuthor),wide(desktop.gitEmail)}.identity();
                if(!emailWarningText(row->user,wide(desktop.gitEmail)).empty())
                    warning=L"当前仓库的隐私邮箱与此档案不匹配";
            } else preview=L"提交前请确认仓库的 user.name 和 user.email";
        }
        set(h,COMMIT_EMAIL_WARNING,warning);set(h,PROFILE_SOURCE,source);set(h,PROFILE_PREVIEW,preview);
        InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);
    }
    void select(HWND h,size_t index) {
        loading=true;choice=index;
        auto row=index<entries.size()?&entries[index]:nullptr;
        set(h,PROFILE_HEADING,row?row->title+(row->group.empty()?L"":L"    ·    "+row->group):L"请选择档案");
        CheckDlgButton(h,OPT_CUSTOM,row && row->custom?BST_CHECKED:BST_UNCHECKED);
        set(h,AUTHOR_NAME,row?row->value.name:L"");
        set(h,AUTHOR_EMAIL,row?row->value.email:L"");
        loading=false;refresh(h);
    }
    void filter(HWND h) {
        auto query=trimCommitField(text(h,QUERY));
        auto match=[&](const std::wstring& field){
            return FindStringOrdinal(FIND_FROMSTART,field.c_str(),-1,query.c_str(),-1,TRUE)>=0;
        };
        enabled(h,PROFILE_CLEAR,!text(h,QUERY).empty());
        send(h,ITEMS,WM_SETREDRAW,FALSE);send(h,ITEMS,LB_RESETCONTENT);visible.clear();
        size_t pos=0;
        for(size_t i=0;i<entries.size();++i) {
            auto& e=entries[i];
            if(!query.empty() && !match(e.title) && !match(e.group) && !match(e.value.name) && !match(e.value.email))continue;
            if(send(h,ITEMS,LB_ADDSTRING,0,LPARAM(e.title.c_str()))<0)continue;
            if(i==choice)pos=visible.size();
            visible.push_back(i);
        }
        send(h,ITEMS,LB_SETCURSEL,pos);send(h,ITEMS,WM_SETREDRAW,TRUE);
        ShowWindow(GetDlgItem(h,ITEMS),visible.empty()?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),visible.empty()?SW_SHOWNA:SW_HIDE);
        select(h,visible.empty()?entries.size():visible[pos]);
        InvalidateRect(h,nullptr,TRUE);
    }
    void save(HWND h) {
        if(issue()!=entries.size())return;
        try {
            auto next=draft;
            for(auto& e:entries)if(e.changed()) {
                if(e.index>=int(accounts.size()) || e.id!=profileId(e.index) || e.title!=profileTitle(e.index)) {
                    set(h,INFO,L"账号已变化，请重新打开选项");return;
                }
                auto profile=next.forAccount(e.id);
                auto author=e.author();
                profile.name=toUtf8(author.name);profile.email=toUtf8(author.email);
                next.update(e.id,profile);
            }
            draft=std::move(next);EndDialog(h,IDOK);
        } catch(const std::exception& e){set(h,INFO,wide(e.what()));}
    }
    void draw(HWND h,const DRAWITEMSTRUCT& item) const {
        auto dc=item.hDC;auto r=item.rcItem;
        auto u=[&](int n){return px(h,n);};
        bool on=(item.itemState&ODS_SELECTED)!=0;
        fill(dc,r,on?highlight:surface);
        if(item.itemID>=visible.size())return;
        auto& e=entries[visible[item.itemID]];
        int mid=(r.top+r.bottom)/2;
        if(on)fill(dc,{r.left,r.top,r.left+u(3),r.bottom},blue);
        if(e.index<0)glyph(dc,REPOSITORY,u(16),mid-u(10),u(20),muted);
        else avatar(h,dc,u(10),mid-u(15),u(30),e.title.substr(e.title.starts_with(L"@")?1:0));
        auto status=e.invalid()?L"需完善":e.changed()?L"已修改":e.index==selected?L"当前":L"";
        label(dc,{u(49),r.top+u(4),r.right-u(59),mid+u(1)},e.title,compactBold,ink);
        label(dc,{r.right-u(58),r.top+u(4),r.right-u(9),mid+u(1)},status,smallFont,e.invalid()?(dark?RGB(255,123,114):RGB(180,35,42)):accent,DT_RIGHT);
        label(dc,{u(49),mid,r.right-u(9),r.bottom-u(4)},e.custom?e.value.email:L"跟随 Git 配置",smallFont,muted);
        if((item.itemState&ODS_FOCUS) && GetFocus()==item.hwndItem)DrawFocusRect(dc,&r);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto f=reinterpret_cast<CommitProfiles*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            f=reinterpret_cast<CommitProfiles*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            for(int id:{HEADING,PROFILE_HEADING})send(h,id,WM_SETFONT,WPARAM(heading));
            for(int id:{PROFILE_SOURCE,PROFILE_COUNT,COMMIT_EMAIL_WARNING,INFO})send(h,id,WM_SETFONT,WPARAM(smallFont));
            send(h,ITEMS,LB_SETITEMHEIGHT,0,px(h,50));
            send(h,QUERY,EM_SETCUEBANNER,TRUE,LPARAM(L"搜索账号、分组、姓名或邮箱"));
            send(h,AUTHOR_NAME,EM_SETCUEBANNER,TRUE,LPARAM(L"Git 提交姓名"));
            send(h,AUTHOR_EMAIL,EM_SETCUEBANNER,TRUE,LPARAM(L"Git 提交邮箱"));
            f->filter(h);return TRUE;
        }
        if(!f)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=ITEMS)return repositoryDivider(w,l);
            f->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg!=WM_COMMAND || f->loading)return FALSE;
        int id=LOWORD(w);
        if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
        if(id==IDOK){f->save(h);return TRUE;}
        if(id==PROFILE_ISSUE) {
            f->choice=f->issue();
            if(text(h,QUERY).empty())f->filter(h);else set(h,QUERY,L"");
            SetFocus(GetDlgItem(h,trimCommitField(text(h,AUTHOR_NAME)).empty()?AUTHOR_NAME:AUTHOR_EMAIL));
            return TRUE;
        }
        if(id==QUERY && HIWORD(w)==EN_CHANGE){f->filter(h);return TRUE;}
        if(id==PROFILE_CLEAR){set(h,QUERY,L"");SetFocus(GetDlgItem(h,QUERY));return TRUE;}
        if(id==ITEMS && HIWORD(w)==LBN_SELCHANGE) {
            size_t pos=send(h,ITEMS,LB_GETCURSEL);
            if(pos<f->visible.size())f->select(h,f->visible[pos]);
            return TRUE;
        }
        if(f->choice>=f->entries.size())return FALSE;
        auto& e=f->entries[f->choice];
        if(id==PROFILE_RESET){e.restore();f->select(h,f->choice);return TRUE;}
        if(id==COMMIT_NOREPLY) {
            f->loading=true;fillCommitAddress(h,true,e.user);f->loading=false;
        } else if(id!=OPT_CUSTOM && !((id==AUTHOR_NAME || id==AUTHOR_EMAIL) && HIWORD(w)==EN_CHANGE))return FALSE;
        e.custom=IsDlgButtonChecked(h,OPT_CUSTOM)==BST_CHECKED;
        e.value={text(h,AUTHOR_NAME),text(h,AUTHOR_EMAIL)};
        f->refresh(h);return TRUE;
    }
};
