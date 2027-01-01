// Only the temporary composer and signoff working directories are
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
        if(self->pass==9 || self->pass==10) {
            check(text(dlg,IDOK)==L"创建空提交" && IsDlgButtonChecked(dlg,COMMIT_SIGN_OFF)==BST_CHECKED &&
                text(dlg,BODY_INPUT).find(L"Signed-off-by: Lin Chen <fixture@example.invalid>")!=std::wstring::npos,__LINE__);
            send(dlg,COMMIT_SIGN_OFF,BM_CLICK);
            check(text(dlg,BODY_INPUT).find(L"Signed-off-by")==std::wstring::npos,__LINE__);
            send(dlg,COMMIT_SIGN_OFF,BM_CLICK);
            set(dlg,AUTHOR_NAME,L"Mina Park");set(dlg,AUTHOR_EMAIL,L"mina@example.invalid");
            auto note=text(dlg,BODY_INPUT);
            check(note.starts_with(L"标记测试基线\r\n\r\nSigned-off-by: Mina Park <mina@example.invalid>\r\n\r\n") &&
                note.find(L"README.md")==note.npos && note.find(L"Lin Chen")==note.npos &&
                note.find(L"不包含文件更改")!=note.npos && active(IDOK),__LINE__);
            if(self->pass==10)check(snapshot(dlg,L"empty-confirm"),__LINE__);
            send(dlg,self->pass==9?IDCANCEL:IDOK,BM_CLICK);
        } else if(self->pass==8) {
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
            set(dlg,QUERY,L"outside");
            send(dlg,CREDIT_LOOKUP,BM_CLICK);
            auto picker=reinterpret_cast<CreditPicker*>(GetWindowLongPtrW(dlg,DWLP_USER));
            check(picker->exact.valid(),__LINE__);
            selected=selected?0:1;
            picker->simulated.set_value(Json{{"ok",true},{"items",Json::array()}});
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
                auto picker=reinterpret_cast<CreditPicker*>(GetWindowLongPtrW(dlg,DWLP_USER));
                check(active(CREDIT_LOOKUP) && !picker->exact.valid() && picker->sent.is_null(),__LINE__);
                set(dlg,QUERY,L"Sam Lee");check(!active(CREDIT_LOOKUP),__LINE__);
                set(dlg,QUERY,L"@SAM-LEE");check(!active(CREDIT_LOOKUP),__LINE__);
                set(dlg,QUERY,L"@sam");check(active(CREDIT_LOOKUP) && active(IDOK),__LINE__);
                send(dlg,CREDIT_LOOKUP,BM_CLICK);
                check(!active(IDOK) && !active(CREDIT_LOOKUP) && picker->exact.valid() &&
                    picker->sent==Json{{"op","commitCoauthor"},{"username","sam"}},__LINE__);
                auto stale=std::move(picker->simulated);
                set(dlg,QUERY,L"elsewhere");set(dlg,QUERY,L"@sam");
                stale.set_value(Json{{"ok",true},{"items",Json::array()}});
                SendMessageW(dlg,WM_TIMER,7,0);
                check(!picker->exact.valid() && active(IDOK) && text(dlg,INFO).starts_with(L"Sam Lee"),__LINE__);
                set(dlg,QUERY,L"@guest");
                check(!active(IDOK) && snapshot(dlg,L"co-authors-lookup"),__LINE__);
                auto finish=[&](Json answer) {
                    send(dlg,CREDIT_LOOKUP,BM_CLICK);
                    check(picker->exact.valid() && !active(IDOK),__LINE__);
                    picker->simulated.set_value(std::move(answer));
                    SendMessageW(dlg,WM_TIMER,7,0);
                };
                finish(Json{{"ok",false}});
                check(active(CREDIT_LOOKUP) && text(dlg,OPT_EMPTY).find(L"失败")!=std::wstring::npos,__LINE__);
                finish(Json{{"ok",true},{"items",Json::array()}});
                check(active(CREDIT_LOOKUP) && !active(IDOK) && text(dlg,OPT_EMPTY).starts_with(L"未找到"),__LINE__);
                finish(Json{{"ok",true},{"items",Json::array({{{"key","Guest"},{"label","Guest User"},{"userId","415"}}})}});
                check(active(IDOK) && !active(CREDIT_LOOKUP) && picker->people.size()==1 &&
                    text(dlg,INFO).starts_with(L"Guest User <415+Guest@users.noreply.github.com>") &&
                    snapshot(dlg,L"co-authors-found"),__LINE__);
                send(dlg,IDOK,BM_CLICK);
                check(picker->people.size()==2 && picker->people.back().email==L"415+Guest@users.noreply.github.com",__LINE__);
                send(dlg,CREDIT_REMOVE,BM_CLICK);
                send(dlg,CREDIT_FIND,BM_CLICK);
                check(picker->people.size()==1 && send(dlg,ITEMS,LB_GETCOUNT)==3 && directory.entries.size()==4,__LINE__);
                std::cout<<"PASS explicit coauthor lookup, stale responses and private preview"<<std::endl;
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
                send(dlg,CREDIT_FIND,BM_CLICK);
                set(dlg,QUERY,L"guest");
                send(dlg,CREDIT_LOOKUP,BM_CLICK);
                auto picker=reinterpret_cast<CreditPicker*>(GetWindowLongPtrW(dlg,DWLP_USER));
                picker->simulated.set_value(Json{{"ok",true},{"items",Json::array({
                    {{"key","guest"},{"label","hidden\u202eXYZ"},{"userId","415"}}})}});
                SendMessageW(dlg,WM_TIMER,7,0);
                check(text(dlg,INFO).starts_with(L"guest <415+guest@users.noreply.github.com>"),__LINE__);
                send(dlg,IDOK,BM_CLICK);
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
#include "windows_spelling.inc"
template<class Settle>
void commitWindows(HWND h,bool night,Settle settle) {
    auto check=CreditDriver::check;
    desktop.open(h,night?"composer-dark":"composer-light");
    check(settle() && rows.size()==1 && desktop.summary(h)==L"创建 说明.md" &&
        desktop.draft(h).empty() && IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    spellingWindows(h);
    set(h,LOCAL_SUMMARY,L"    ");
    check(!IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    set(h,LOCAL_SUMMARY,std::wstring(49,L'字')+L"😀");
    check(!IsWindowVisible(GetDlgItem(h,SUMMARY_HINT)),__LINE__);
    set(h,LOCAL_SUMMARY,std::wstring(50,L'字')+L"😀");
    check(IsWindowVisible(GetDlgItem(h,SUMMARY_HINT)),__LINE__);
    auto longDraft=desktop.draft(h);
    auto selectedFiles=localView.choices;
    OptionDriver{OPT_SUMMARY_WARN}.run(h,7);
    check(!IsWindowVisible(GetDlgItem(h,SUMMARY_HINT)) && desktop.draft(h)==longDraft &&
        selectedFiles==localView.choices && IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    OptionDriver{OPT_SUMMARY_WARN}.run(h,7);
    check(IsWindowVisible(GetDlgItem(h,SUMMARY_HINT)) && desktop.draft(h)==longDraft &&
        selectedFiles==localView.choices,__LINE__);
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
    {
        check(desktop.canLeaveAmend(h),__LINE__);
        set(h,LOCAL_BODY,L"正在编辑的说明");
        const auto edited=desktop.draft(h);
        desktop.switchFromPicker(h,{{"op","checkout"},{"target","other"},{"version",desktop.version}});
        check(!desktop.task.valid() && !localView.amendSha.empty() && desktop.draft(h)==edited &&
            text(h,STATUS).find(L"完成或取消")!=std::wstring::npos,__LINE__);
        desktop.open(h,"other-folder");
        createBranch(h,false,"other");
        check(!desktop.task.valid() && desktop.draft(h)==edited && !desktop.canLeaveAmend(h),__LINE__);
    }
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
    check(desktop.task.valid() && commitButton.state==CommitButton::Writing &&
        text(h,LOCAL_COMMIT)==L"正在提交…" && !IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)) &&
        snapshot(h,L"commit-writing"),__LINE__);
    check(settle() && desktop.version.at("head")!=before.at("head") && rows.empty() &&
        desktop.draft(h).empty() && !IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    set(h,LOCAL_SUMMARY,L"没有更改");
    check(commitButton.state==CommitButton::Empty && !IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    set(h,LOCAL_SUMMARY,L"");
    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle() && localLog && rows.size()==2 && localView.summary.people.size()==3 &&
        text(h,LOG_PEOPLE)==L"查看提交署名    3 人" && creditCaption(rows.at(1))==L"Mina Park、Lin Chen",__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    check(snapshot(h,L"history-coauthors"),__LINE__);
    send(h,LOG_EXPAND,BM_CLICK);
    auto expandedCredits=text(h,LOG_MESSAGE);
    check(expandedCredits.find(L"共同作者    李琳 <lin@example.invalid>")!=expandedCredits.npos &&
          expandedCredits.find(L"共同作者    Sam Lee <214+sam-lee@users.noreply.github.com>")!=expandedCredits.npos &&
          snapshot(h,L"history-coauthor-details"),__LINE__);
    send(h,LOG_EXPAND,BM_CLICK);
    check(GetFocus()==GetDlgItem(h,ITEMS),__LINE__);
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
    check(settle() && localView.summary.author==L"Mina Park、Lin Chen",__LINE__);
    send(h,LOG_EXPAND,BM_CLICK);
    check(text(h,LOG_MESSAGE).find(L"提交者    Lin Chen <fixture@example.invalid>")!=std::wstring::npos,__LINE__);
    SetWindowPos(h,nullptr,0,0,820,530,SWP_NOZORDER);
    check(snapshot(h,L"history-committer"),__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !IsWindowVisible(GetDlgItem(h,LOG_PEOPLE)),__LINE__);
    std::cout<<"PASS history attribution, coauthors, distinct committer, filtering, clipboard and range"<<std::endl;

    desktop.open(h,night?"signoff-dark":"signoff-light");
    check(settle() && rows.size()==3 && localView.selection==1 && !localView.allowEmpty &&
        !localView.signOff && IsWindowVisible(GetDlgItem(h,COMMIT_OPTIONS)),__LINE__);
    send(h,PICK_ALL,BM_CLICK);
    if(localView.selection)send(h,PICK_ALL,BM_CLICK);
    check(settle() && !localView.selection,__LINE__);
    set(h,LOCAL_SUMMARY,L"标记测试基线");
    check(!IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    desktop.toggleCommitOption(h,COMMIT_SIGN_OFF);
    check(!IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    send(h,LOG_AMEND,BM_CLICK);
    menu=commitOptionsMenu();
    check(!localView.amendSha.empty() && (GetMenuState(menu,COMMIT_ALLOW_EMPTY,MF_BYCOMMAND)&MF_GRAYED) &&
        IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    DestroyMenu(menu);
    desktop.toggleCommitOption(h,COMMIT_ALLOW_EMPTY);
    check(!localView.allowEmpty,__LINE__);
    send(h,LOG_AMEND,BM_CLICK);
    desktop.toggleCommitOption(h,COMMIT_ALLOW_EMPTY);
    menu=commitOptionsMenu();
    check((GetMenuState(menu,COMMIT_ALLOW_EMPTY,MF_BYCOMMAND)&MF_CHECKED) &&
        (GetMenuState(menu,COMMIT_SIGN_OFF,MF_BYCOMMAND)&MF_CHECKED),__LINE__);
    DestroyMenu(menu);
    set(h,LOCAL_SUMMARY,L" ");
    check(!IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    set(h,LOCAL_SUMMARY,L"标记测试基线");
    auto original=desktop.version;
    check(IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)) && text(h,LOCAL_COMMIT)==L"创建空提交…" &&
        snapshot(h,L"empty-commit"),__LINE__);
    driver.run(h,9);
    check(desktop.version==original && localView.allowEmpty && text(h,LOCAL_SUMMARY)==L"标记测试基线",__LINE__);
    driver.run(h,10);
    check(settle() && desktop.version.at("head")!=original.at("head") &&
        desktop.version.at("index")==original.at("index") && desktop.staged==1 && rows.size()==3 &&
        !localView.selection && !localView.allowEmpty && localView.signOff && desktop.draft(h).empty(),__LINE__);
    set(h,LOCAL_SUMMARY,L"还有改动");
    check(!IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)),__LINE__);
    desktop.changeDraft(h,{{"branch","other"}});
    check(!localView.signOff && !localView.allowEmpty,__LINE__);
    desktop.changeDraft(h,desktop.version);
    set(h,LOCAL_SUMMARY,L"");
    std::cout<<"PASS commit options, sign-off identity, cancellation, empty commit and excluded changes"<<std::endl;
}
