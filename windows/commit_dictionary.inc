// Edit a private copy. A filter changes only the rows, never the set saved for
// the account which opened the dialog.
struct CommitDictionary {
    CommitSpelling::Scope target=spelling.scope();
    mygh::spelling::Dictionary words=preferences.dictionary(target.owner);
    std::vector<std::wstring> visible;
    std::string key;
    bool current() const {return target==spelling.scope() && localMode && !localLog;}
    void filter(HWND h,const std::string& keep={}) {
        auto query=trimCommitField(text(h,QUERY));
        key=mygh::spelling::wordKey(query);
        bool known=words.contains(key),full=words.size()>=mygh::spelling::maxWords;
        visible.clear();
        send(h,ITEMS,WM_SETREDRAW,FALSE);send(h,ITEMS,LB_RESETCONTENT);
        int selection=0;
        for(const auto& word:words) {
            auto name=wide(word);
            if(!query.empty() && FindStringOrdinal(FIND_FROMSTART,name.c_str(),int(name.size()),
                query.c_str(),int(query.size()),TRUE)<0)continue;
            if(send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)name.c_str())!=LRESULT(visible.size()))break;
            if(word==keep || word==key)selection=int(visible.size());
            visible.push_back(std::move(name));
        }
        if(!visible.empty())send(h,ITEMS,LB_SETCURSEL,selection);
        send(h,ITEMS,WM_SETREDRAW,TRUE);
        ShowWindow(GetDlgItem(h,ITEMS),visible.empty()?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),visible.empty()?SW_SHOWNA:SW_HIDE);
        set(h,OPT_EMPTY,words.empty()?L"还没有收录单词":L"没有匹配的单词");
        set(h,DICTIONARY_COUNT,std::to_wstring(words.size())+L" / "+std::to_wstring(mygh::spelling::maxWords));
        enabled(h,DICTIONARY_ADD,!key.empty() && !known && !full);
        enabled(h,DICTIONARY_REMOVE,!visible.empty());
        enabled(h,IDOK,words!=preferences.dictionary(target.owner));
        set(h,INFO,full?L"词典已满，移除旧词后可继续添加。":
            known?L"已收录该词，匹配时忽略大小写。":
            !query.empty() && key.empty()?L"可添加 3–48 个英文字母组成的单词，\r\n中间可含英文撇号。":
            !key.empty()?L"点「添加」收录输入的词，再点「保存」。":
            L"仅在本机对当前账号生效。\r\n收录的词不再显示拼写提示。");
        RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& d) const {
        auto r=d.rcItem;
        bool on=d.itemState&ODS_SELECTED,focus=GetFocus()==d.hwndItem;
        fill(d.hDC,r,on?(focus?blue:highlight):surface);
        if(d.itemID>=visible.size())return;
        if(on)fill(d.hDC,{r.left,r.top,r.left+px(h,3),r.bottom},blue);
        r.left+=px(h,12);r.right-=px(h,8);
        label(d.hDC,r,visible[d.itemID],compactFont,on && focus?white:ink);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        auto form=reinterpret_cast<CommitDictionary*>(GetWindowLongPtrW(h,DWLP_USER));
        if(msg==WM_INITDIALOG) {
            form=reinterpret_cast<CommitDictionary*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
            styleDialog(h);
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
            send(h,DICTIONARY_COUNT,WM_SETFONT,(WPARAM)compactFont,TRUE);
            auto who=selected<0?std::wstring(L"未登录"):wide(display(accounts.at(selected)));
            set(h,HEADING,L"提交词典    ·    "+who);
            send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"筛选或添加英文单词");
            send(h,QUERY,EM_SETLIMITTEXT,256);
            RECT r{};GetClientRect(GetDlgItem(h,ITEMS),&r);
            send(h,ITEMS,LB_SETITEMHEIGHT,0,std::max<int>(px(h,28),r.bottom/6));
            form->filter(h);SetFocus(GetDlgItem(h,QUERY));return FALSE;
        }
        if(!form)return FALSE;
        if(msg==WM_DRAWITEM) {
            if(w!=ITEMS)return repositoryDivider(w,l);
            form->draw(h,*reinterpret_cast<const DRAWITEMSTRUCT*>(l));return TRUE;
        }
        if(msg==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        if(msg!=WM_COMMAND)return FALSE;
        auto id=LOWORD(w);
        if(id==IDCANCEL || !form->current()){EndDialog(h,IDCANCEL);return TRUE;}
        if(id==QUERY && HIWORD(w)==EN_CHANGE){form->filter(h);return TRUE;}
        if(id==ITEMS && (HIWORD(w)==LBN_SETFOCUS || HIWORD(w)==LBN_KILLFOCUS)) {
            InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);return TRUE;
        }
        if(!IsWindowEnabled(GetDlgItem(h,id)))return TRUE;
        if(id==DICTIONARY_ADD) {
            auto value=form->key;
            if(!value.empty() && form->words.size()<mygh::spelling::maxWords) {
                form->words.insert(value);
                set(h,QUERY,L"");form->filter(h,value);SetFocus(GetDlgItem(h,QUERY));
            }
        } else if(id==DICTIONARY_REMOVE) {
            auto row=size_t(send(h,ITEMS,LB_GETCURSEL));
            if(row<form->visible.size()) {
                auto next=row+1<form->visible.size()?row+1:row?row-1:row;
                auto keep=toUtf8(form->visible[next]);
                form->words.erase(toUtf8(form->visible[row]));
                form->filter(h,keep);
                SetFocus(GetDlgItem(h,form->visible.empty()?QUERY:ITEMS));
            }
        } else if(id==IDOK) {
            if(spelling.saveDictionary(GetParent(h),form->target,form->words))EndDialog(h,IDOK);
            else set(h,INFO,L"词典未保存。请检查本机选项或重新打开应用。");
        } else return FALSE;
        return TRUE;
    }
};
void manageCommitDictionary(HWND h) {
    if(optionsUnavailable){set(h,STATUS,L"无法读取本机选项，原词典已保留");return;}
    CommitDictionary form;
    if(DialogBoxParamW(app,MAKEINTRESOURCEW(DICTIONARY_DIALOG),h,CommitDictionary::proc,(LPARAM)&form)==IDOK)
        set(h,STATUS,L"已保存当前账号的提交词典");
}
