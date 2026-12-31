// Keep keyboard focus in the edit control. A response can populate only the
// repository directory that requested it, never a different profile's draft.
struct CommitCompletion {
    struct Scope {
        unsigned revision=0;
        std::string owner,path,origin,repo;
        bool operator==(const Scope&) const=default;
    };
    struct Directory {
        std::future<Json> task;
        Scope requested,loaded;
        std::vector<mygh::CommitHint> entries;
        ULONGLONG expires=0;
        bool failed=false;
#ifdef MYGH_SCREEN_FIXTURE
        std::promise<Json> simulated;
        Json query;
#endif
        void clear() {entries.clear();expires=0;failed=false;loaded={};}
        void start(const Scope& scope,bool users) {
            requested=scope;
            Json q={{"op",users?"commitMentions":"commitIssues"},{"repo",scope.repo}};
#ifdef MYGH_SCREEN_FIXTURE
            query=q;simulated=std::promise<Json>{};task=simulated.get_future();
#else
            task=request(accounts.at(selected),std::move(q));
#endif
        }
        bool poll(const Scope& scope) {
            if(!task.valid() || task.wait_for(0s)!=std::future_status::ready)return false;
            auto result=task.get();
            if(requested!=scope)return true;
            clear();loaded=scope;failed=!result.value("ok",false);
            expires=GetTickCount64()+(failed?15000:60000);
            if(!failed)for(auto& row:result.at("items"))
                entries.push_back({wide(row.value("key","")),wide(row.value("label","")),row.value("pull",false),wide(row.value("userId",""))});
            return true;
        }
    } issues,mentions;
    int field=0,pressed=-1;
    wchar_t swallow=0;
    bool inserting=false,composing=false,waiting=false;
    Scope active;
    mygh::CommitToken token;
    std::vector<size_t> matches;
    std::wstring caption;
    ULONGLONG due=0;
    Scope scope() const {
        if(!localMode || localLog || localView.stash || localView.merging() || desktop.busy())return {};
        return {generation,settingsOwner(),desktop.path,desktop.origin.value("repo",""),desktop.contributionRepo()};
    }
    Directory& directory(){return token.trigger==L'@'?mentions:issues;}
    const std::vector<mygh::CommitHint>& items() {
        return token.trigger==L':'?mygh::commitEmoji():directory().entries;
    }
    mygh::CommitToken atCaret(HWND h,int id) const {
        DWORD first=0,last=0;
        send(h,id,EM_GETSEL,(WPARAM)&first,(LPARAM)&last);
        if(first!=last)return {};
        return mygh::commitToken(text(h,id),first);
    }
    bool current(HWND h) const {
        return field && GetFocus()==GetDlgItem(h,field) && IsWindowVisible(GetFocus()) &&
            !composing && active==scope() && token==atCaret(h,field);
    }
    void hide(HWND h) {
        if(listTips.list==GetDlgItem(h,HINT_LIST))listTips.clear();
        if(GetCapture()==GetDlgItem(h,HINT_LIST))ReleaseCapture();
        for(int id:{HINT_LIST,HINT_TITLE})ShowWindow(GetDlgItem(h,id),SW_HIDE);
        send(h,HINT_LIST,LB_RESETCONTENT);
        pressed=-1;matches.clear();
    }
    void close(HWND h) {
        if(!field)return;
        field=0;waiting=false;token={};hide(h);
    }
    void reset(HWND h) {
        close(h);issues.clear();mentions.clear();
    }
    std::wstring key(const mygh::CommitHint& item) const {
        return token.trigger+item.key+(token.trigger==L':'?L":":L"");
    }
    std::wstring full(const mygh::CommitHint& item) const {
        auto prefix=token.trigger==L':'?std::wstring{}:wide(active.repo)+(token.trigger==L'#'?L"":L"    ");
        return prefix+key(item)+L"    "+item.label+(item.pull?L"    PR":L"");
    }
    void render(HWND h) {
        hide(h);
        auto emoji=token.trigger==L':';
        auto& data=directory();
        bool failed=!emoji && !waiting && data.failed;
        if(!waiting && !failed)matches=mygh::rankCommitHints(items(),token.query);
        if(matches.empty() && !waiting && !failed){close(h);return;}
        caption=emoji?L"表情":std::wstring(1,token.trigger)+L"  "+wide(active.repo);
        if(!emoji && active.repo!=active.origin)caption=L"上游  "+caption;
        if(waiting)caption=L"正在读取 "+wide(active.repo)+L"…";
        if(failed)caption=L"加载失败，按 Ctrl+空格重试";
        auto u=[&](int n){return px(h,n);};
        auto rect=inputBounds(h,GetDlgItem(h,field));
        int top=int(rect.top)-u(5),row=u(29),head=u(27);
        int visible=std::min<int>({int(matches.size()),6,std::max(1,(top-head-contentTop(h))/row)});
        int left=u(8),width=u(emoji?200:token.trigger==L'@'?220:300);
        auto list=GetDlgItem(h,HINT_LIST);
        send(h,HINT_LIST,LB_SETITEMHEIGHT,0,row);
        for(auto index:matches) {
            auto title=full(items().at(index));
            send(h,HINT_LIST,LB_ADDSTRING,0,(LPARAM)title.c_str());
        }
        if(visible) {
            send(h,HINT_LIST,LB_SETCURSEL,0);
            SetWindowPos(list,HWND_TOP,left,top-visible*row,width,visible*row,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        }
        set(h,HINT_TITLE,caption);
        SetWindowPos(GetDlgItem(h,HINT_TITLE),HWND_TOP,left,top-visible*row-head,width,head,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    }
    void update(HWND h,int id,bool force=false) {
        if(inserting || composing || GetFocus()!=GetDlgItem(h,id))return;
        auto part=atCaret(h,id);
        auto now=scope();
        if(!part.trigger || now.path.empty() || (part.trigger!=L':' &&
           (selected<0 || accounts.at(selected).contains("sshRepo") || now.repo.empty()))) {
            close(h);return;
        }
        field=id;active=now;token=std::move(part);
        auto& data=directory();
        waiting=token.trigger!=L':' && (force || data.task.valid() || data.loaded!=active || data.expires<=GetTickCount64());
        if(waiting)due=GetTickCount64()+(force?0:180);
        render(h);
    }
    void poll(HWND h) {
        if(!field && !issues.task.valid() && !mentions.task.valid())return;
        auto now=scope();
        if(field && (active!=now || GetFocus()!=GetDlgItem(h,field)))close(h);
        for(auto data:{&issues,&mentions}) {
            if(data->poll(now) && field && waiting && data==&directory() && data->loaded==active) {
                if(!current(h)){close(h);return;}
                waiting=false;render(h);
            }
        }
        if(field && waiting && !directory().task.valid() && GetTickCount64()>=due) {
            if(!current(h)){close(h);return;}
            directory().start(active,token.trigger==L'@');
        }
    }
    void accept(HWND h,int row) {
        if(!current(h) || size_t(row)>=matches.size()){close(h);return;}
        const auto& item=items().at(matches.at(row));
        auto replacement=token.trigger==L':'?item.label:key(item);
        if(token.trigger==L'#' && active.repo!=active.origin)replacement=wide(active.repo)+replacement;
        auto draft=text(h,field);
        if(token.end==draft.size())replacement+=L' ';
        auto range=token;int id=field;
        close(h);
        if(draft.size()-(range.end-range.start)+replacement.size()>size_t(send(h,id,EM_GETLIMITTEXT)))return;
        inserting=true;
        send(h,id,EM_SETSEL,range.start,range.end);
        send(h,id,EM_REPLACESEL,TRUE,(LPARAM)replacement.c_str());
        send(h,id,EM_SCROLLCARET);
        inserting=false;
    }
    void describe(HWND h,int row) {
        if(size_t(row)>=matches.size())return;
        RECT r{};
        if(send(h,HINT_LIST,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR)return;
        listTips.clear();listTips.list=GetDlgItem(h,HINT_LIST);listTips.index=row;
        listTips.show(listTips.list,row,{px(h,10),r.bottom-px(h,10)},full(items().at(matches.at(row))));
    }
    bool input(HWND h,int id,UINT msg,WPARAM w,LPARAM l) {
        if(id==HINT_LIST) {
            if(msg==WM_CAPTURECHANGED)pressed=-1;
            if(msg==WM_MOUSELEAVE || msg==WM_MOUSEWHEEL || msg==WM_VSCROLL)listTips.clear();
            if(msg!=WM_LBUTTONDOWN && msg!=WM_LBUTTONUP && msg!=WM_MOUSEMOVE && msg!=WM_MOUSEHOVER)return false;
            auto hit=send(h,id,LB_ITEMFROMPOINT,0,l);
            int row=HIWORD(hit)?-1:LOWORD(hit);
            if(msg==WM_MOUSEHOVER){describe(h,row);return true;}
            if(row>=0 && send(h,id,LB_GETCURSEL)!=row){listTips.clear();send(h,id,LB_SETCURSEL,row);}
            if(msg==WM_LBUTTONDOWN){pressed=row;SetCapture(GetDlgItem(h,id));}
            if(msg==WM_MOUSEMOVE) {
                TRACKMOUSEEVENT tracker{sizeof tracker,TME_HOVER|TME_LEAVE,GetDlgItem(h,id),500};TrackMouseEvent(&tracker);
            }
            if(msg==WM_LBUTTONUP) {
                bool choose=pressed>=0 && pressed==row;
                if(GetCapture()==GetDlgItem(h,id))ReleaseCapture();
                if(choose)accept(h,row);
            }
            return true;
        }
        if(id!=LOCAL_SUMMARY && id!=LOCAL_BODY)return false;
        if(msg==WM_IME_STARTCOMPOSITION){composing=true;close(h);}
        if(msg==WM_IME_COMPOSITION && !composing)close(h);
        if(msg==WM_IME_ENDCOMPOSITION)composing=false;
        if(msg==WM_KILLFOCUS){composing=false;swallow=0;close(h);}
        if(msg==WM_SETTEXT || msg==WM_LBUTTONDOWN || msg==WM_CUT || msg==WM_UNDO ||
           msg==EM_SETSEL || msg==EM_REPLACESEL || msg==WM_PASTE)close(h);
        if(msg==WM_CHAR && swallow && std::exchange(swallow,wchar_t{})==w)return true;
        if(msg==WM_KEYUP)swallow=0;
        if(composing || (msg!=WM_GETDLGCODE && msg!=WM_KEYDOWN))return false;
        if(msg==WM_KEYDOWN)swallow=0;
        bool retry=w==VK_SPACE && GetKeyState(VK_CONTROL)<0 && atCaret(h,id).trigger;
        if(retry) {
            if(msg==WM_KEYDOWN){update(h,id,true);swallow=L' ';}
            return true;
        }
        if(!field || id!=field)return false;
        bool choose=!matches.empty() && (w==VK_RETURN || w==VK_TAB || w==VK_UP || w==VK_DOWN || w==VK_F1);
        if((!choose && w!=VK_ESCAPE) || GetKeyState(VK_SHIFT)<0 || GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_MENU)<0) {
            if(msg==WM_KEYDOWN && (w==VK_LEFT || w==VK_RIGHT || w==VK_HOME || w==VK_END ||
                w==VK_PRIOR || w==VK_NEXT || w==VK_RETURN || w==VK_TAB || w==VK_UP || w==VK_DOWN))close(h);
            return false;
        }
        if(msg==WM_GETDLGCODE)return true;
        int row=int(send(h,HINT_LIST,LB_GETCURSEL)),n=int(matches.size());
        listTips.clear();
        if(w==VK_ESCAPE){swallow=VK_ESCAPE;close(h);}
        else if(w==VK_RETURN || w==VK_TAB){swallow=wchar_t(w);accept(h,row);}
        else if(w==VK_F1)describe(h,row);
        else send(h,HINT_LIST,LB_SETCURSEL,(row+(w==VK_DOWN?1:n-1))%n);
        return true;
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) {
        auto dc=d.hDC;auto r=d.rcItem;
        auto u=[&](int value){return px(h,value);};
        bool title=d.CtlID==HINT_TITLE,on=!title && (d.itemState&ODS_SELECTED);
        fill(dc,r,title?canvas:on?blue:surface);
        fill(dc,{r.left,r.top,r.left+1,r.bottom},border());
        fill(dc,{r.right-1,r.top,r.right,r.bottom},border());
        if(title || (!on && r.top>0))fill(dc,{r.left,r.top,r.right,r.top+1},border());
        RECT list{};GetClientRect(GetDlgItem(h,HINT_LIST),&list);
        if(title || r.bottom==list.bottom)
            fill(dc,{r.left,r.bottom-1,r.right,r.bottom},border());
        r.left+=u(10);r.right-=u(10);
        if(title) {
            if(!matches.empty()) {
                auto room=r.right-r.left-labelWidth(dc,caption,uiFonts(h).compactBold)-u(12);
                for(auto keys:{L"↑↓ 选择    Tab 插入",L"Tab 插入"}) {
                    int width=labelWidth(dc,keys,uiFonts(h).smallFont);
                    if(width>room)continue;
                    label(dc,r,keys,uiFonts(h).smallFont,muted,DT_RIGHT);
                    r.right-=width+u(12);break;
                }
            }
            label(dc,r,caption,uiFonts(h).compactBold,muted);return;
        }
        if(d.itemID>=matches.size())return;
        const auto& item=items().at(matches[d.itemID]);
        auto color=on?white:ink;
        if(token.trigger==L'@') {
            avatar(h,dc,r.left,(r.top+r.bottom-u(16))/2,u(16),item.key);r.left+=u(22);
        } else if(token.trigger==L':') {
            int mid=(r.top+r.bottom)/2;
            emojiTiles.draw(h,dc,{r.left,mid-u(10),r.left+u(20),mid+u(10)},item.label,color);
            r.left+=u(29);
        } else {
            glyph(dc,item.pull?PICKER_PULLS:FORK_ISSUE,r.left,(r.top+r.bottom-u(15))/2,u(15),on?white:muted);
            r.left+=u(23);
        }
        auto titleText=key(item);
        bool issue=token.trigger==L'#';
        auto font=issue?uiFonts(h).compactFont:uiFonts(h).compactBold;
        label(dc,r,titleText,font,on?white:issue?muted:ink);
        r.left+=labelWidth(dc,titleText,font)+u(8);
        if(token.trigger!=L':' && r.right>r.left)label(dc,r,item.label,issue?uiFonts(h).compactBold:uiFonts(h).compactFont,issue?color:on?white:muted);
    }
} completion;
void resetCompletion(HWND h){completion.reset(h);}
