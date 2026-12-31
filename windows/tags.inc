std::string joinedTags(const Json& tags) {
    std::string names;
    for(const auto& tag:tags) {
        if(!names.empty())names+=' ';
        names+=tag.at("name").get_ref<const std::string&>();
    }
    return names;
}
// Dialog data is a copy. History can finish loading another page while a
// modal dialog pumps messages, invalidating references to the original row.
struct TagDialog {
    int command;
    Json request,tags;
    std::wstring route;
    std::string path;
    std::future<Json> lookup;
    int index=-1,loading=-1;
    std::vector<std::string> samples;
    void suggest(HWND h) {
        samples=mygh::tagSuggestions(localView.tagNames,readField(h,TAG_NAME));
        auto area=dialogFieldRect(h,GetDlgItem(h,TAG_SAMPLE_EMPTY),0);
        bool empty=samples.empty();
        if(empty)set(h,TAG_SAMPLE_EMPTY,localView.tagNames.empty()?L"仓库中还没有标签":L"没有匹配的已有标签");
        ShowWindow(GetDlgItem(h,TAG_SAMPLE_EMPTY),empty?SW_SHOWNA:SW_HIDE);
        int left=area.left,gap=px(h,8);
        for(int id=TAG_SAMPLE_FIRST;id<=TAG_SAMPLE_LAST;++id) {
            size_t i=id-TAG_SAMPLE_FIRST;
            auto button=GetDlgItem(h,id);
            if(i>=samples.size()) {ShowWindow(button,SW_HIDE);continue;}
            auto value=wide(samples[i]);
            int remaining=int(samples.size()-i);
            int room=(area.right-left+gap)/remaining-gap;
            auto dc=GetDC(button);
            int width=std::clamp(labelWidth(dc,value,(HFONT)send(h,id,WM_GETFONT))+px(h,24),std::min(px(h,56),room),room);
            ReleaseDC(button,dc);
            set(h,id,value);
            SetWindowPos(button,nullptr,left,area.top,width,area.bottom-area.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
            left+=width+gap;
        }
    }
    void reuse(HWND h,int id) const {
        size_t i=id-TAG_SAMPLE_FIRST;
        if(i>=samples.size())return;
        // Setting the field synchronously recomputes the suggestions.
        auto value=wide(samples[i]);
        SetFocus(GetDlgItem(h,TAG_NAME));
        set(h,TAG_NAME,value);
        auto first=value.find_last_not_of(L"0123456789");
        send(h,TAG_NAME,EM_SETSEL,first==value.npos?0:first+1,value.size());
        send(h,TAG_NAME,EM_SCROLLCARET);
    }
    // Reserve the largest layout required by the choices before showing the
    // window. A late lookup must never move a confirmation under the pointer.
    void fitPreview(HWND h) const {
        auto field=GetDlgItem(h,TAG_DETAILS);
        auto box=dialogFieldRect(h,field,0);
        auto dc=GetDC(field);
        auto old=SelectObject(dc,(HFONT)send(h,TAG_DETAILS,WM_GETFONT));
        TEXTMETRICW font{};GetTextMetricsW(dc,&font);
        SelectObject(dc,old);ReleaseDC(field,dc);
        if(!font.tmHeight)return;
        bool annotated=std::any_of(tags.begin(),tags.end(),[](const Json& tag){return tag.value("annotated",false);});
        int lines=(annotated?8:3)+(command==TAG_PUSH?1:0);
        int height=lines*font.tmHeight+px(h,4);
        int gap=box.bottom-box.top-height;
        if(gap<=0)return;
        SetWindowPos(field,nullptr,0,0,box.right-box.left,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        for(int id:{INFO,TAG_COPY_ALL,IDOK,IDCANCEL}) {
            auto item=GetDlgItem(h,id);
            auto r=dialogFieldRect(h,item,0);
            SetWindowPos(item,nullptr,r.left,r.top-gap,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        }
        RECT frame{};GetWindowRect(h,&frame);
        SetWindowPos(h,nullptr,frame.left,frame.top+gap/2,frame.right-frame.left,frame.bottom-frame.top-gap,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    void validate(HWND h) {
        auto name=readField(h,TAG_NAME);
        auto message=readField(h,TAG_MESSAGE);
        message.erase(std::remove(message.begin(),message.end(),'\r'),message.end());
        std::wstring note;
        if(name.empty())note=L"请填写标签名称。";
        else if(!mygh::validTagName(name))note=L"名称无效，请检查空格、连续的点或斜杠等字符。";
        else if(localView.tagNames.contains(name))note=L"本地已有同名标签，请使用其他名称。";
        else if(!message.empty() && message.find_first_not_of(" \t\n")==std::string::npos)
            note=L"请填写附注，或清空说明以创建轻量标签。";
        else if(!message.empty() && !request.contains("tagger"))
            note=L"附注需要 Git 姓名和邮箱。请先配置并按 F5 刷新，或清空附注。";
        bool valid=note.empty();
        if(valid) {
            request["name"]=name;request["message"]=message;
            note=message.empty()?L"将创建轻量标签。不会切换分支或推送到远程。":
                L"附注作者    "+wide(request.at("tagger").value("name",""))+L"  <"+
                wide(request.at("tagger").value("email",""))+L">";
        }
        set(h,INFO,note);enabled(h,IDOK,valid);
    }
    void select(HWND h) {
        enabled(h,IDOK,false);
        index=int(send(h,TAG_CHOICE,CB_GETCURSEL));
        set(h,TAG_DETAILS,L"正在读取标签…");
        if(size_t(index)>=tags.size())return;
        auto name=wide(tags.at(index).value("name",""));
        auto title=command==TAG_DELETE?L"删除本地标签  ":command==TAG_PUSH?L"发布标签  ":L"标签详情  ";
        set(h,HEADING,title+name);
        if(lookup.valid())return;
        loading=index;
        auto q=tags.at(index);
        q["op"]="tagDetails";
        lookup=std::async(std::launch::async,[folder=path,q]{return mygh::local(folder,q);});
        SetTimer(h,1,30,nullptr);
    }
    void poll(HWND h) {
        if(!lookup.valid() || lookup.wait_for(0s)!=std::future_status::ready)return;
        KillTimer(h,1);
        auto info=lookup.get();
        // Only the most recent selection can enable confirmation.
        if(loading!=index){select(h);return;}
        if(!info.value("ok",false)) {
            set(h,TAG_DETAILS,wide(info.value("error","请关闭窗口并刷新标签")));
            updateBodyScroll(h,TAG_DETAILS);return;
        }
        const auto& tag=tags.at(index);
        std::wstring detail=(tag.value("annotated",false)?L"附注标签    ":L"轻量标签    ")+wide(tag.value("name",""));
        if(localView.pendingTag(tag))detail+=L"    ·    待发布到 origin";
        detail+=L"\r\n提交    "+wide(tag.value("sha",""));
        if(tag.value("annotated",false))detail+=L"\r\n标签对象    "+wide(tag.value("target",""));
        if(command==TAG_PUSH)detail+=L"\r\n远程    "+wide(request.value("repo",""));
        if(info.contains("author"))detail+=L"\r\n创建者    "+wide(info.value("author",""))+
            L"  <"+wide(info.value("email",""))+L">";
        if(info.contains("message"))detail+=L"\r\n\r\n"+commitText(info.value("message",""));
        if(info.value("truncated",false))detail+=L"\r\n… 附注预览已截断";
        set(h,TAG_DETAILS,detail);
        updateBodyScroll(h,TAG_DETAILS);
        enabled(h,IDOK,text(h,TAG_DETAILS)==detail);
    }
};
INT_PTR CALLBACK tagProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<TagDialog*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<TagDialog*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);styleDialog(h);
        send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
        set(h,HEADING,wide(form->request.value("title","")));
        set(h,ROUTE_TITLE,form->route);
        if(form->command==TAG_CREATE) {
            send(h,TAG_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如 v1.0.0");
            send(h,TAG_MESSAGE,EM_SETCUEBANNER,TRUE,(LPARAM)L"留空创建轻量标签");
            send(h,TAG_MESSAGE,EM_SETLIMITTEXT,65535);
            form->suggest(h);form->validate(h);updateBodyScroll(h,TAG_MESSAGE);
            SetFocus(GetDlgItem(h,TAG_NAME));return FALSE;
        }
        bool publish=form->command==TAG_PUSH,remove=form->command==TAG_DELETE;
        set(h,ROUTE_TITLE,form->route+L"    ·    "+wide(form->request.value("title","")));
        if(publish || remove || form->tags.size()<2)ShowWindow(GetDlgItem(h,TAG_COPY_ALL),SW_HIDE);
        SetWindowTextW(h,publish?L"发布标签到 origin":remove?L"删除本地标签":L"提交标签");
        set(h,IDOK,publish?L"确认发布":remove?L"删除本地标签":L"复制标签名");
        set(h,INFO,publish?L"将上传标签和关联对象，可能触发自动发布。不会覆盖远程同名标签。":
            remove?L"仅删除本地标签，提交和远程标签会保留。附注或签名可能无法恢复。":
            form->tags.size()>1?L"选择标签查看详情，或复制全部标签名。":L"可在「提交操作」中发布标签或删除本地标签。");
        for(const auto& tag:form->tags) {
            auto name=wide(tag.value("name",""));
            if(send(h,TAG_CHOICE,CB_ADDSTRING,0,(LPARAM)name.c_str())<0){EndDialog(h,IDCANCEL);return TRUE;}
        }
        send(h,TAG_CHOICE,CB_SETCURSEL,0);
        bool single=form->tags.size()==1;
        if(single) {
            auto choice=GetDlgItem(h,TAG_CHOICE),details=GetDlgItem(h,TAG_DETAILS);
            RECT above{},box{};
            GetWindowRect(choice,&above);GetWindowRect(details,&box);
            DWORD_PTR padding{};
            GetWindowSubclass(details,fieldFocus,1,&padding);
            box.top=above.top+HIWORD(padding);
            MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&box),2);
            ShowWindow(choice,SW_HIDE);
            MoveWindow(details,box.left,box.top,box.right-box.left,box.bottom-box.top,TRUE);
        }
        form->fitPreview(h);updateBodyScroll(h,TAG_DETAILS);
        form->select(h);
        SetFocus(GetDlgItem(h,publish || remove?IDCANCEL:single?TAG_DETAILS:TAG_CHOICE));return FALSE;
    }
    if(msg==WM_TIMER && w==1 && form){form->poll(h);return TRUE;}
    if(msg!=WM_COMMAND || !form)return FALSE;
    int id=LOWORD(w);
    if(id==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(form->command==TAG_CREATE && id>=TAG_SAMPLE_FIRST && id<=TAG_SAMPLE_LAST && HIWORD(w)==BN_CLICKED) {
        form->reuse(h,id);return TRUE;
    }
    if((id==TAG_NAME || id==TAG_MESSAGE) && HIWORD(w)==EN_CHANGE) {
        if(id==TAG_NAME)form->suggest(h);
        else updateBodyScroll(h,TAG_MESSAGE);
        form->validate(h);return TRUE;
    }
    if(id==TAG_CHOICE && HIWORD(w)==CBN_SELCHANGE){form->select(h);return TRUE;}
    if(id==TAG_COPY_ALL && form->command==LOG_TAGS) {
        form->request["name"]=joinedTags(form->tags);
        EndDialog(h,IDOK);return TRUE;
    }
    if(id!=IDOK)return FALSE;
    if(form->command==TAG_CREATE)form->validate(h);
    else if(form->index!=send(h,TAG_CHOICE,CB_GETCURSEL)){form->select(h);return TRUE;}
    if(!IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
    if(form->command!=TAG_CREATE)form->request.update(form->tags.at(form->index));
    form->request["confirmed"]=true;
    EndDialog(h,IDOK);return TRUE;
}

// Keep the direct object ID as well as the commit. A menu can outlive a
// background refresh, and a name alone cannot identify an annotated tag.
struct TagChoice {
    int action;
    Json tag;
    unsigned accountGeneration,viewRevision;
};
std::wstring menuText(std::wstring name);
struct CommitTagMenu {
    static constexpr int first=30000,limit=24;
    std::map<int,TagChoice> choices;

    void append(HMENU menu,const Json& tags,int action,const wchar_t* label,bool enabled,unsigned revision) {
        const auto flags=enabled?MF_ENABLED:MF_GRAYED;
        bool copy=action==LOG_COPY_TAGS;
        auto add=[&](HMENU parent,int command,const Json& tag,std::wstring caption) {
            if(action==TAG_PUSH && localView.pendingTag(tag))caption+=L"    ↑ 待发布";
            if(AppendMenuW(parent,MF_STRING|flags,command,menuText(caption).c_str()))
                choices.emplace(command,TagChoice{action,tag,generation,revision});
        };
        // Keep very large lists and long names in the full-size picker.
        if(tags.size()>limit || std::any_of(tags.begin(),tags.end(),[](const Json& tag) {
            return wide(tag.value("name","")).size()>48;
        })) {
            if(!copy || tags.size()==1)AppendMenuW(menu,MF_STRING|flags,action,(std::wstring(label)+(copy?L"":L"…")).c_str());
            return;
        }
        if(tags.size()==1) {
            add(menu,action,tags.front(),std::wstring(label)+L"  "+wide(tags.front().value("name",""))+(copy?L"":L"…"));
            return;
        }
        auto sub=CreatePopupMenu();
        if(!sub)return;
        for(const auto& tag:tags)
            add(sub,first+int(choices.size()),tag,wide(tag.value("name",""))+(copy?L"":L"…"));
        if(!AppendMenuW(menu,MF_POPUP|flags,UINT_PTR(sub),label))DestroyMenu(sub);
    }
};
