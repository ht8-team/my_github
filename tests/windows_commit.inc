// Only the temporary composer-light / composer-dark working directories are
// written here. The workflow reads back the resulting commit with Git.
struct CreditDriver {
    int pass=0;
    bool seen=false;
    ULONGLONG deadline{};
    static void check(bool ok,int line) {
        if(!ok){std::cerr<<"Commit composer failed at line "<<line<<std::endl;std::exit(244);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CreditDriver*>(GetPropW(owner,L"CreditDriver"));
        if(!self)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        if(self->seen)return;
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
        self->seen=true;
        auto active=[&](int id){return IsWindowEnabled(GetDlgItem(dlg,id))!=FALSE;};
        if(self->pass==8) {
            check(GetDlgItem(dlg,PEOPLE_IDENTITY) && send(dlg,ITEMS,LB_GETCOUNT)==3 &&
                text(dlg,PEOPLE_IDENTITY)==L"Lin Chen <fixture@example.invalid>" && snapshot(dlg,L"history-people"),__LINE__);
            send(dlg,ITEMS,LB_SETCURSEL,1);
            SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
            check(text(dlg,PEOPLE_IDENTITY)==L"李琳 <lin@example.invalid>",__LINE__);
            auto verifyCopy=[&](int id,const wchar_t* expected) {
                send(dlg,id,BM_CLICK);
                check(OpenClipboard(dlg)!=FALSE,__LINE__);
                auto data=GetClipboardData(CF_UNICODETEXT);
                auto value=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
                bool ok=value && std::wstring_view(value)==expected;
                if(value)GlobalUnlock(data);
                CloseClipboard();check(ok,__LINE__);
            };
            verifyCopy(PEOPLE_COPY,L"李琳 <lin@example.invalid>");
            set(dlg,QUERY,L"SAM-LEE@");
            check(send(dlg,ITEMS,LB_GETCOUNT)==1 && text(dlg,PEOPLE_IDENTITY)==
                L"Sam Lee <214+sam-lee@users.noreply.github.com>" && snapshot(dlg,L"history-people-filter"),__LINE__);
            verifyCopy(PEOPLE_EMAIL,L"214+sam-lee@users.noreply.github.com");
            set(dlg,QUERY,L"missing");
            check(!active(PEOPLE_COPY) && !active(PEOPLE_EMAIL) && text(dlg,PEOPLE_IDENTITY).empty(),__LINE__);
            set(dlg,QUERY,L"共同作者");
            check(send(dlg,ITEMS,LB_GETCOUNT)==2 && active(PEOPLE_COPY),__LINE__);
            send(dlg,IDCANCEL,BM_CLICK);
        } else if(self->pass==4) {
            check(text(dlg,AUTHOR_NAME)==L"Lin Chen" && text(dlg,AUTHOR_EMAIL)==L"fixture@example.invalid" &&
                text(dlg,COMMIT_SOURCE).find(L"Git 配置")!=std::wstring::npos && snapshot(dlg,L"commit-identity"),__LINE__);
            self->pass=5;self->seen=false;
            send(dlg,COMMIT_GIT_OPTIONS,BM_CLICK);
        } else if(self->pass==5) {
            check(send(dlg,OPT_NAV,LB_GETCURSEL)==1 && IsWindowVisible(GetDlgItem(dlg,AUTHOR_EMAIL)),__LINE__);
            send(dlg,IDCANCEL,BM_CLICK);
        } else if(self->pass==7) {
            send(dlg,CREDIT_FIND,BM_CLICK);
            check(completion.mentions.task.valid() && !active(IDOK),__LINE__);
            selected=selected?0:1;
            SendMessageW(dlg,WM_TIMER,7,0);
        } else if(self->pass<2) {
            check(IsWindowVisible(GetDlgItem(dlg,CREDIT_COUNT)),__LINE__);
            if(!self->pass) {
                check(!active(CREDIT_ADD) && !active(CREDIT_REMOVE) && active(IDOK) &&
                    IsWindowVisible(GetDlgItem(dlg,CREDIT_EMPTY)),__LINE__);
                set(dlg,AUTHOR_NAME,L"李琳");set(dlg,AUTHOR_EMAIL,L"bad@@example.invalid");
                check(!active(IDOK) && !active(CREDIT_ADD),__LINE__);
                set(dlg,AUTHOR_EMAIL,L" lin@example.invalid ");
                check(active(CREDIT_ADD),__LINE__);
                send(dlg,CREDIT_ADD,BM_CLICK);
                check(active(CREDIT_REMOVE) && active(IDOK) && send(dlg,CREDIT_LIST,LB_GETCOUNT)==1,__LINE__);
                set(dlg,AUTHOR_NAME,L"Lin");set(dlg,AUTHOR_EMAIL,L"LIN@EXAMPLE.INVALID");
                check(!active(CREDIT_ADD) && text(dlg,INFO).find(L"已在")!=std::wstring::npos,__LINE__);
                check(!active(CREDIT_FIND),__LINE__);
                set(dlg,AUTHOR_NAME,L"");set(dlg,AUTHOR_EMAIL,L"");
                check(active(CREDIT_FIND) && IsWindowVisible(GetDlgItem(dlg,CREDIT_FIND)),__LINE__);
                send(dlg,CREDIT_FIND,BM_CLICK);
                auto& directory=completion.mentions;
                check(directory.task.valid() && !active(IDOK) && !active(CREDIT_RELOAD) &&
                    directory.query==Json{{"op","commitMentions"},{"repo","octo-lab/composer"}},__LINE__);
                directory.simulated.set_value(Json{{"ok",false}});
                SendMessageW(dlg,WM_TIMER,7,0);
                check(active(CREDIT_RELOAD) && !active(IDOK) && text(dlg,OPT_EMPTY).find(L"失败")!=std::wstring::npos,__LINE__);
                send(dlg,CREDIT_RELOAD,BM_CLICK);
                check(directory.task.valid(),__LINE__);
                auto names=Json::array({{{"key","octo-lin"},{"label","Lin Chen"},{"userId","120"}},
                    {{"key","sam-lee"},{"label","Sam Lee"},{"userId","214"}},
                    {{"key","wei"},{"label","<invalid>"},{"userId","315"}},
                    {{"key","without-id"},{"label","No ID"}}});
                directory.simulated.set_value(Json{{"ok",true},{"items",names}});
                SendMessageW(dlg,WM_TIMER,7,0);
                check(send(dlg,ITEMS,LB_GETCOUNT)==3 && GetFocus()==GetDlgItem(dlg,QUERY),__LINE__);
                send(dlg,QUERY,WM_KEYDOWN,VK_UP);
                wchar_t fallback[100]{};
                check(send(dlg,ITEMS,LB_GETTEXTLEN,2)<100 && send(dlg,ITEMS,LB_GETTEXT,2,(LPARAM)fallback)!=LB_ERR &&
                    trimCommitField(fallback)==L"@wei" && text(dlg,INFO).starts_with(L"wei <315+wei@users.noreply.github.com>"),__LINE__);
                set(dlg,QUERY,L"@missing");
                check(!active(IDOK) && !IsWindowVisible(GetDlgItem(dlg,ITEMS)),__LINE__);
                set(dlg,QUERY,L"@sam");check(active(IDOK) && send(dlg,ITEMS,LB_GETCOUNT)==1,__LINE__);
                set(dlg,QUERY,L"");send(dlg,QUERY,WM_KEYDOWN,VK_DOWN);
                check(text(dlg,INFO).starts_with(L"Sam Lee <214+sam-lee@users.noreply.github.com>") &&
                    snapshot(dlg,L"co-authors-github"),__LINE__);
                send(dlg,IDOK,BM_CLICK);
                send(dlg,CREDIT_FIND,BM_CLICK);
                check(!directory.task.valid() && send(dlg,ITEMS,LB_GETCOUNT)==3,__LINE__);
                set(dlg,QUERY,L"Sam Lee");
                check(!active(IDOK) && text(dlg,INFO).find(L"已在")!=std::wstring::npos,__LINE__);
                send(dlg,CREDIT_RELOAD,BM_CLICK);
                check(directory.task.valid(),__LINE__);
                names[0]["label"]=std::string(94,'W');
                directory.simulated.set_value(Json{{"ok",true},{"items",names}});
                SendMessageW(dlg,WM_TIMER,7,0);
                set(dlg,QUERY,L"@sam");
                check(!active(IDOK) && text(dlg,INFO).find(L"已在")!=std::wstring::npos,__LINE__);
                set(dlg,QUERY,L"@octo");
                check(active(IDOK) && text(dlg,INFO).starts_with(L"120+octo-lin@users.noreply.github.com") &&
                    snapshot(dlg,L"co-authors-long"),__LINE__);
                send(dlg,IDCANCEL,BM_CLICK);
                check(send(dlg,CREDIT_LIST,LB_GETCOUNT)==2 && active(IDOK) && snapshot(dlg,L"co-authors"),__LINE__);
                send(dlg,IDOK,BM_CLICK);
            } else {
                send(dlg,CREDIT_REMOVE,BM_CLICK);
                check(send(dlg,CREDIT_LIST,LB_GETCOUNT)==1,__LINE__);
                send(dlg,IDCANCEL,BM_CLICK);
            }
        } else if(self->pass==6) {
            auto preview=GetDlgItem(dlg,BODY_INPUT);
            auto note=text(dlg,BODY_INPUT);
            auto file=note.rfind(L"docs/说明.md");
            check(file!=note.npos && (GetWindowLongPtrW(preview,GWL_STYLE)&WS_VSCROLL) &&
                send(dlg,BODY_INPUT,EM_GETFIRSTVISIBLELINE)==0,__LINE__);
            send(dlg,BODY_INPUT,EM_LINESCROLL,0,send(dlg,BODY_INPUT,EM_GETLINECOUNT));
            auto pos=send(dlg,BODY_INPUT,EM_POSFROMCHAR,file);
            RECT area{};GetClientRect(preview,&area);
            check(send(dlg,BODY_INPUT,EM_GETFIRSTVISIBLELINE)>0 && short(HIWORD(pos))>=0 &&
                short(HIWORD(pos))<area.bottom && snapshot(dlg,L"commit-scrolled"),__LINE__);
            send(dlg,IDCANCEL,BM_CLICK);
        } else {
            auto note=text(dlg,BODY_INPUT);
            check(note.starts_with(L"创建 说明.md\r\n\r\n记录快捷键和菜单入口。\r\n\r\n"
                L"Co-authored-by: 李琳 <lin@example.invalid>\r\nCo-authored-by: Sam Lee <214+sam-lee@users.noreply.github.com>") &&
                note.find(L"docs/说明.md")!=note.npos && active(IDOK),__LINE__);
            if(self->pass==2) {
                set(dlg,AUTHOR_EMAIL,L"214+SAM-LEE@users.noreply.github.com");
                send(dlg,IDOK,BM_CLICK);
                check(IsWindow(dlg) && text(dlg,INFO).find(L"重复")!=note.npos,__LINE__);
                send(dlg,IDCANCEL,BM_CLICK);
            } else {
                check(!(GetWindowLongPtrW(GetDlgItem(dlg,BODY_INPUT),GWL_STYLE)&WS_VSCROLL) && snapshot(dlg,L"co-authors-confirm"),__LINE__);
                send(dlg,IDOK,BM_CLICK);
            }
        }
    }
    void run(HWND h,int index) {
        pass=index;seen=false;deadline=GetTickCount64()+12000;
        check(SetPropW(h,L"CreditDriver",this) && SetTimer(h,97,40,tick),__LINE__);
        send(h,index==8?LOG_PEOPLE:index==4?COMMIT_IDENTITY:(index<2 || index==7)?CREDIT_EDIT:LOCAL_COMMIT,BM_CLICK);
        KillTimer(h,97);RemovePropW(h,L"CreditDriver");
        check(seen,__LINE__);
    }
};
template<class Settle>
void commitWindows(HWND h,bool night,Settle settle) {
    auto check=CreditDriver::check;
    desktop.open(h,night?"composer-dark":"composer-light");
    check(settle() && rows.size()==1 && desktop.summary(h)==L"创建 说明.md" &&
        desktop.draft(h).empty() && IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    set(h,LOCAL_SUMMARY,L"    ");
    check(!IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    set(h,LOCAL_SUMMARY,std::wstring(49,L'字')+L"😀");
    check(!IsWindowVisible(GetDlgItem(h,SUMMARY_HINT)),__LINE__);
    set(h,LOCAL_SUMMARY,L"记录仓库快捷键和菜单入口，补充使用外部编辑器时的注意事项，并说明切换工作区时如何恢复当前的提交草稿和选择");
    check(IsWindowVisible(GetDlgItem(h,SUMMARY_HINT)) && IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)) &&
        snapshot(h,L"commit-length"),__LINE__);
    set(h,LOCAL_SUMMARY,L"");
    check(!IsWindowVisible(GetDlgItem(h,SUMMARY_HINT)) && desktop.summary(h)==L"创建 说明.md",__LINE__);
    CreditDriver driver;
    auto initialAccount=selected;
    driver.run(h,7);
    check(selected!=initialAccount && desktop.draft(h).empty(),__LINE__);
    completion.mentions.simulated.set_value(Json{{"ok",true},{"items",Json::array()}});
    completion.poll(h);
    check(!completion.mentions.task.valid() && completion.mentions.loaded!=completion.scope(),__LINE__);
    selected=initialAccount;
    driver.run(h,0);
    auto draft=desktop.draft(h);
    check(draft.people.size()==2 && text(h,CREDIT_EDIT)==L"李琳  +1",__LINE__);
    driver.run(h,1);
    check(desktop.draft(h)==draft,__LINE__);
    driver.run(h,4);
    check(driver.pass==5 && desktop.draft(h)==draft,__LINE__);
    desktop.changeDraft(h,{{"branch","other"}});
    check(desktop.draft(h).empty(),__LINE__);
    desktop.changeDraft(h,desktop.version);
    check(desktop.draft(h)==draft,__LINE__);
    auto account=selected;
    selected=account?0:1;
    desktop.changeDraft(h,desktop.version);
    check(desktop.draft(h).empty(),__LINE__);
    selected=account;desktop.changeDraft(h,desktop.version);
    check(desktop.draft(h)==draft,__LINE__);
    send(h,LOG_AMEND,BM_CLICK);
    check(!localView.amendSha.empty() && desktop.people.empty(),__LINE__);
    send(h,LOG_AMEND,BM_CLICK);
    check(localView.amendSha.empty() && desktop.draft(h)==draft,__LINE__);
    set(h,LOCAL_BODY,L"Co-authored-by: Sam <214+sam-lee@users.noreply.github.com>");
    check(credited(text(h,LOCAL_BODY),desktop.people.at(1)),__LINE__);
    send(h,LOCAL_COMMIT,BM_CLICK);
    check(!desktop.task.valid() && text(h,STATUS).find(L"重复")!=std::wstring::npos,__LINE__);
    std::wstring longBody;
    for(int i=1;i<=20;++i)longBody+=L"步骤 "+std::to_wstring(i)+L"\r\n";
    send(h,LOCAL_BODY,EM_SETSEL,0,-1);
    send(h,LOCAL_BODY,EM_REPLACESEL,TRUE,(LPARAM)longBody.c_str());
    check(text(h,STATUS)!=Desktop::duplicateNotice,__LINE__);
    driver.run(h,6);
    check(text(h,LOCAL_BODY)==longBody && desktop.people==draft.people,__LINE__);
    send(h,LOCAL_BODY,EM_SETSEL,0,-1);
    send(h,LOCAL_BODY,EM_REPLACESEL,TRUE,(LPARAM)L"记录快捷键和菜单入口。");
    check(text(h,STATUS)!=Desktop::duplicateNotice,__LINE__);
    auto before=desktop.version;
    SetWindowPos(h,nullptr,0,0,820,530,SWP_NOZORDER);
    check(snapshot(h,L"commit-small"),__LINE__);
    RECT list{},authors{},button{};
    GetWindowRect(GetDlgItem(h,ITEMS),&list);GetWindowRect(GetDlgItem(h,CREDIT_EDIT),&authors);
    GetWindowRect(GetDlgItem(h,LOCAL_COMMIT),&button);
    check(list.bottom-list.top>=px(h,29) && authors.bottom<button.top,__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    driver.run(h,2);
    check(desktop.version==before && desktop.people.size()==2 && text(h,LOCAL_SUMMARY).empty(),__LINE__);
    driver.run(h,3);
    check(settle() && desktop.version.at("head")!=before.at("head") && rows.empty() &&
        desktop.draft(h).empty() && !IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle() && localLog && rows.size()==2 && localView.summary.people.size()==3 &&
        text(h,LOG_PEOPLE)==L"查看提交署名    3 人" && creditCaption(rows.at(1))==L"Mina Park、Lin Chen",__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    check(snapshot(h,L"history-coauthors"),__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_F1);
    check(listTips.visible && listTips.content.find(L"共同作者    李琳")!=std::wstring::npos &&
        listTips.content.find(L"Sam Lee")!=std::wstring::npos,__LINE__);
    send(h,ITEMS,WM_KEYDOWN,VK_ESCAPE);
    driver.run(h,8);
    check(historyClick(h,1,MK_SHIFT) && settle() && localView.commits.multiple() &&
        !IsWindowVisible(GetDlgItem(h,LOG_PEOPLE)),__LINE__);
    auto menu=commitMenu(1);
    check(GetMenuState(menu,LOG_PEOPLE,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    DestroyMenu(menu);
    Contributors group(1);
    check(group.people.size()==4 && group.people.at(0).value("count",0)==2,__LINE__);
    auto preview=CreateDialogParamW(app,MAKEINTRESOURCEW(PEOPLE_DIALOG),h,Contributors::window,(LPARAM)&group);
    check(preview && snapshot(preview,L"history-people-range"),__LINE__);
    DestroyWindow(preview);
    desktop.selectCommits(h,1,{},1);
    check(settle() && localView.summary.author==L"Mina Park、Lin Chen" &&
        text(h,LOG_MESSAGE).find(L"提交者    Lin Chen <fixture@example.invalid>")!=std::wstring::npos,__LINE__);
    send(h,LOG_EXPAND,BM_CLICK);
    SetWindowPos(h,nullptr,0,0,820,530,SWP_NOZORDER);
    check(snapshot(h,L"history-committer"),__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !IsWindowVisible(GetDlgItem(h,LOG_PEOPLE)),__LINE__);
    std::cout<<"PASS history attribution, coauthors, distinct committer, filtering, clipboard and range"<<std::endl;
}
