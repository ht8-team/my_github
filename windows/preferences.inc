#include "signing.inc"
// A modal draft owns every change until Save. The renderer can preview a
// palette without changing the active profile, diff selection or stored theme.
void updateTheme(HWND owner,HWND dialog,prefs::Theme theme,int style) {
    bool next=themeIsDark(theme);
    if(next==dark && style==appliedStyle)return;
    dark=next;applyPalette(style);
    send(owner,DETAIL,EM_SETBKGNDCOLOR,0,surface);
    reader.repaint(owner);
    commitLinks.format(owner);
    BOOL useDark=dark;
    for(HWND window:{owner,dialog})if(window) {
        DwmSetWindowAttribute(window,20,&useDark,sizeof useDark);
        RedrawWindow(window,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW|RDW_FRAME);
    }
}

void drawThemeChoice(HWND h,const DRAWITEMSTRUCT& item,prefs::Theme current) {
    auto dc=item.hDC;
    auto r=item.rcItem;
    int mode=int(item.CtlID)-OPT_LIGHT;
    bool chosen=mode==current;
    auto u=[&](int n){return px(h,n);};
    fill(dc,r,surface);
    RECT view=r;view.bottom-=u(27);
    inputFrame(h,dc,view,chosen);
    InflateRect(&view,-u(4),-u(4));
    int width=view.right-view.left,height=view.bottom-view.top;
    // Draw the same workspace in each preview, split down the middle for Auto.
    for(bool dim:{false,true}) {
        if(mode!=prefs::systemDefault && dim!=(mode==prefs::night))continue;
        int state=SaveDC(dc);
        if(mode==prefs::systemDefault)IntersectClipRect(dc,dim?view.left+width/2:view.left,view.top,
            dim?view.right:view.left+width/2,view.bottom);
        auto block=[&](int a,int b,int c,int d,COLORREF color) {
            fill(dc,{view.left+width*a/100,view.top+height*b/100,view.left+width*c/100,view.top+height*d/100},color);
        };
        auto colors=mygh::appearance::colors(appliedStyle,dim);
        auto base=fromRgb(colors.paper),side=fromRgb(colors.canvas);
        auto textColor=dim?RGB(108,126,146):RGB(166,179,193);
        fill(dc,view,base);
        block(0,0,100,21,toolbar);
        for(int x:{4,36,68})block(x,8,x+19,12,RGB(182,194,206));
        block(0,21,33,100,side);block(0,31,33,45,fromRgb(colors.selection));
        for(int y:{36,51,66})block(4,y,26,y+4,textColor);
        block(4,84,29,94,blue);
        block(33,43,100,56,dim?RGB(75,35,39):RGB(255,225,225));
        block(33,56,100,69,dim?RGB(20,61,40):RGB(210,249,218));
        for(int y:{34,48,61,75,87})block(40,y,y==48?91:y==75?67:81,y+4,textColor);
        RestoreDC(dc,state);
    }
    RECT caption{0,view.bottom+u(6),r.right,r.bottom};
    label(dc,caption,text(h,item.CtlID),bodyFont,chosen?accent:ink,DT_CENTER);
    if(item.itemState&ODS_FOCUS)DrawFocusRect(dc,&caption);
}

Json probeRoute(const Json& account) {
    Json route={{"mode",account.value("mode","direct")}};
    if(route["mode"]!="direct")for(auto key:{"host","port","user","password"})
        if(account.contains(key))route[key]=account.at(key);
    return route;
}

template<size_t N>
void drawSettingsTab(HWND h,const DRAWITEMSTRUCT& item,const wchar_t* const (&names)[N],const int (&icons)[N]) {
    auto dc=item.hDC;auto r=item.rcItem;
    auto u=[&](int n){return px(h,n);};
    bool on=(item.itemState&ODS_SELECTED)!=0;
    fill(dc,r,on?highlight:surface);
    if(item.itemID>=std::size(names))return;
    if(on)fill(dc,{0,r.top,u(3),r.bottom},blue);
    glyph(dc,icons[item.itemID],u(14),(r.top+r.bottom-u(17))/2,u(17),on?accent:muted);
    if((item.itemState&ODS_FOCUS) && !(SendMessageW(item.hwndItem,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)) {
        auto focus=r;InflateRect(&focus,-u(5),-u(2));
        SetDCBrushColor(dc,accent);FrameRect(dc,&focus,(HBRUSH)GetStockObject(DC_BRUSH));
    }
    r.left+=u(41);
    label(dc,r,names[item.itemID],bodyFont,on?accent:ink);
}

#include "accessibility.inc"
#include "commit_profiles.inc"
struct OptionsForm {
    prefs::Settings draft=preferences;
    bool loadingIdentity=false;
    FontSet sample;
    ~OptionsForm(){sample.release();}
    void sampleSize(HWND h,int size) {
        draft.textSize=size;
        CheckRadioButton(h,OPT_SIZE_COMPACT,OPT_SIZE_LARGE,OPT_SIZE_COMPACT+size-12);
        sample.release();
        sample=createFonts(GetDpiForWindow(h)*100,size);
        for(int id:{OPT_LINK_SAMPLE,OPT_MARKS_SAMPLE})InvalidateRect(GetDlgItem(h,id),nullptr,FALSE);
    }
    static HMENU accountMenu(int index) {
        auto menu=CreatePopupMenu();
        AppendMenuW(menu,MF_STRING|(index==selected?MF_GRAYED:0),OPT_SWITCH,L"切换到此账号");
        AppendMenuW(menu,MF_STRING,COMMIT_PROFILES,L"编辑提交身份…");
        AppendMenuW(menu,MF_STRING,ACCOUNT_REPOS,L"管理仓库…");
        AppendMenuW(menu,MF_STRING,EDIT_ACCOUNT,L"编辑账号与代理…");
        return menu;
    }
    static LRESULT CALLBACK accountList(HWND list,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
        auto h=GetParent(list);
        if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS)InvalidateRect(h,nullptr,TRUE);
        if(msg!=WM_LBUTTONDOWN && msg!=WM_CONTEXTMENU)return DefSubclassProc(list,msg,w,l);
        POINT pt{short(LOWORD(l)),short(HIWORD(l))};
        int index=int(send(h,ITEMS,LB_GETCURSEL));
        RECT area{};GetClientRect(list,&area);
        if(msg==WM_CONTEXTMENU && l==-1) {
            if(index<0 || send(h,ITEMS,LB_GETITEMRECT,index,(LPARAM)&area)==LB_ERR)return 0;
            pt={area.right-px(h,16),area.bottom};
        } else {
            if(msg==WM_CONTEXTMENU)ScreenToClient(list,&pt);
            if(msg==WM_LBUTTONDOWN && pt.x<area.right-px(h,36))return DefSubclassProc(list,msg,w,l);
            auto hit=send(h,ITEMS,LB_ITEMFROMPOINT,0,MAKELPARAM(pt.x,pt.y));
            index=LOWORD(hit);
            if(HIWORD(hit) || send(h,ITEMS,LB_GETITEMRECT,index,(LPARAM)&area)==LB_ERR || !PtInRect(&area,pt))return 0;
        }
        SetFocus(list);send(h,ITEMS,LB_SETCURSEL,index);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),(LPARAM)list);
        ClientToScreen(list,&pt);
        auto menu=accountMenu(index);
        int action=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTALIGN,pt.x,pt.y,0,h,nullptr);
        DestroyMenu(menu);
        if(action)PostMessageW(h,WM_COMMAND,action,0);
        return 0;
    }
    int choice=selected<0 && !accounts.empty()?0:selected;
    int page=0;
    std::future<Json> task;
    static constexpr const wchar_t* names[]={L"账号",L"Git",L"外观",L"网络",L"集成",L"辅助功能",L"高级",L"提示"};
    static constexpr int count=int(mygh::appearance::styles.size());
    void indicatorExample(HWND h) const {
        set(h,OPT_INDICATORS_KEY,draft.repositoryIndicators?
            L"示例中本地领先 2 个提交、落后 1 个提交，蓝点表示有未提交的改动。":
            L"手动检查的结果只保留到关闭仓库列表。");
        InvalidateRect(GetDlgItem(h,OPT_INDICATORS_SAMPLE),nullptr,FALSE);
    }
    void draw(HWND h,const DRAWITEMSTRUCT& item) {
        if(item.CtlID==OPT_INDICATORS_SAMPLE) {
            auto dc=item.hDC;auto r=item.rcItem;
            auto u=[&](int n){return px(h,n);};
            fill(dc,r,border());InflateRect(&r,-1,-1);fill(dc,r,surface);
            InflateRect(&r,-u(10),0);
            glyph(dc,REPOSITORY,r.left,(r.top+r.bottom-u(16))/2,u(16),muted);
            r.left+=u(23);
            if(draft.repositoryIndicators)drawRepositoryIndicators(h,dc,r,2,1,true,false,false);
            else label(dc,r,L"按 F5 检查",smallFont,muted,DT_RIGHT);
            label(dc,r,L"octo-lab / orbit",bodyFont,ink);
            return;
        }
        if(item.CtlID==OPT_LINK_SAMPLE || item.CtlID==OPT_MARKS_SAMPLE) {
            drawAccessibilitySample(h,item,draft,sample);return;
        }
        int style=int(item.CtlID)-STYLE_FIRST;
        if(style>=0 && style<count) {
            auto dc=item.hDC;auto r=item.rcItem;
            auto u=[&](int n){return px(h,n);};
            bool on=draft.style==style;
            fill(dc,r,surface);
            auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
            auto pen=SelectObject(dc,GetStockObject(DC_PEN));
            SetDCPenColor(dc,on?accent:border());
            SetDCBrushColor(dc,on?highlight:surface);
            RoundRect(dc,0,0,r.right,r.bottom,u(10),u(10));
            int mid=r.bottom/2;
            auto color=fromRgb(mygh::appearance::styles[style].action);
            SetDCBrushColor(dc,color);SetDCPenColor(dc,color);
            Ellipse(dc,u(7),mid-u(8),u(23),mid+u(8));
            SelectObject(dc,pen);SelectObject(dc,brush);
            if(on)glyph(dc,PICKER_LIST,u(8),mid-u(7),u(14),white);
            r.left=u(25);r.right-=u(3);
            label(dc,r,text(h,item.CtlID),smallFont,on?accent:ink,DT_CENTER);
            if(item.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
            return;
        }

        if(item.CtlID>=OPT_LIGHT && item.CtlID<=OPT_SYSTEM){drawThemeChoice(h,item,draft.theme);return;}
        auto dc=item.hDC;auto r=item.rcItem;
        if(item.CtlID!=OPT_NAV && item.CtlID!=ITEMS){fill(dc,r,border());return;}
        auto u=[&](int n){return px(h,n);};
        bool on=(item.itemState&ODS_SELECTED)!=0;
        if(item.CtlID==ITEMS) {
            bool focus=GetFocus()==item.hwndItem;
            fill(dc,r,on && focus?highlight:surface);
            if(item.itemID>=accounts.size())return;
            auto& profile=accounts[item.itemID];
            int mid=(r.top+r.bottom)/2;
            auto login=wide(profile.value("login",""));
            auto title=wide(display(profile));
            if(int(item.itemID)==selected)title+=L"    ·    当前账号";
            auto description=profile.contains("sshRepo")?wide(profile.value("sshRepo","")):L"GitHub.com";
            if(!profile.value("group","").empty())description+=L"   ·   "+wide(profile.value("group",""));
            avatar(h,dc,u(12),mid-u(17),u(34),login);
            label(dc,{u(56),r.top+u(5),r.right-u(105),mid},title,compactBold,ink);
            label(dc,{u(56),mid,r.right-u(105),r.bottom-u(5)},description,smallFont,muted);
            label(dc,{r.right-u(101),r.top,r.right-u(39),r.bottom},routeName(profile),smallFont,muted,DT_CENTER);
            for(int x:{14,20,26})fill(dc,{r.right-u(x)-u(1),mid-u(1),r.right-u(x)+u(2),mid+u(2)},ink);
            if(item.itemID+1<accounts.size())fill(dc,{0,r.bottom-1,r.right,r.bottom},border());
            return;
        }
        constexpr int icons[]={ACCOUNTS,BRANCH_PICK,OPT_LIGHT,OPT_ACCOUNT,TOOL_EDITOR,OPT_UNDERLINE,DIFF_OPTIONS,SUMMARY_HINT};
        drawSettingsTab(h,item,names,icons);
    }
    void detach(HWND h) {
        KillTimer(h,12);
        if(task.valid())jobs.push_back({0,std::move(task)});
    }
    void choose(HWND h,int index) {
        detach(h);choice=index;
        bool valid=choice>=0;
        send(h,ITEMS,LB_SETCURSEL,choice);
        for(int id:{OPT_EDIT,TEST_BUTTON,OPT_ACCOUNT})enabled(h,id,valid);
        set(h,NETWORK_HINT,valid?L"":L"请先在账号页添加账号。");
        if(!valid){set(h,OPT_ACCOUNT,L"尚未登录");set(h,ROUTE_TITLE,L"");return;}
        auto& p=accounts.at(choice);
        set(h,OPT_ACCOUNT,wide(display(p)));
        auto route=routeName(p);
        if(p.value("mode","direct")!="direct")
            route+=L"     "+wide(p.value("host",""))+L":"+std::to_wstring(p.value("port",0));
        set(h,ROUTE_TITLE,route);
    }
    void showPage(HWND h,int index) {
        if(index<0 || size_t(index)>=std::size(names))return;
        page=index;
        auto group=[&](int tab,std::initializer_list<int> ids) {
            for(int id:ids)ShowWindow(GetDlgItem(h,id),page==tab?SW_SHOWNA:SW_HIDE);
        };
        for(int i=0;i<count;++i)ShowWindow(GetDlgItem(h,STYLE_FIRST+i),page==2?SW_SHOWNA:SW_HIDE);
        group(0,{OPT_ADD,STORAGE_INFO});
        group(1,{COMMIT_PROFILES,OPT_CUSTOM,OPT_NAME,OPT_EMAIL,AUTHOR_NAME,AUTHOR_EMAIL,OPT_BRANCH,NEW_BRANCH,OPT_GIT_HINT,OPT_AUTO_LFS,OPT_SIGNING});
        showCommitAddress(h,true,page==1);
        group(2,{OPT_WORKTREES,OPT_LIGHT,OPT_DARK,OPT_SYSTEM,OPT_WIDTH_LABEL,OPT_WIDTH,OPT_SECTION,OPT_SPLIT,OPT_ABSOLUTE,
                 OPT_DATE_LABEL,OPT_DATE,OPT_TIME_LABEL,OPT_TIME,OPT_NUMBER_LABEL,OPT_NUMBER});
        group(4,{TOOL_LABEL,TOOL_CHOICE,TOOL_PATH,TOOL_BROWSE,OPT_EDITOR_NOTE,OPT_SHELL_LABEL,OPT_SHELL,OPT_SHELL_NOTE});
        group(5,{OPT_SIZE_LABEL,OPT_SIZE_COMPACT,OPT_SIZE_STANDARD,OPT_SIZE_LARGE,OPT_UNDERLINE,OPT_UNDERLINE_HINT,OPT_LINK_SAMPLE,OPT_MARKS,OPT_MARKS_HINT,OPT_MARKS_SAMPLE});
        group(6,{OPT_REOPEN,OPT_REOPEN_HINT,OPT_FOCUS_REFRESH,OPT_REFRESH_HINT,OPT_INDICATORS,OPT_INDICATORS_HINT,
                 OPT_INDICATORS_SAMPLE,OPT_INDICATORS_KEY});
        group(7,{OPT_SWITCH_SECTION,OPT_SWITCH_ASK,OPT_SWITCH_BRING,OPT_SWITCH_LEAVE,OPT_SWITCH_HINT,
                 OPT_SUMMARY_SECTION,OPT_SUMMARY_WARN,OPT_SUMMARY_NOTE});
        if(page==4) {
            externalTools.scan();
            externalTools.render(h,draft.editor,false);
            set(h,OPT_SHELL,ExternalTools::terminal(draft.commandPrompt));
        }
        group(3,{OPT_ROUTE_LABEL,OPT_ACCOUNT,ROUTE_TITLE,TEST_BUTTON,OPT_EDIT,ROUTE_CENTER,NETWORK_HINT,OPT_NETWORK_HINT});
        ShowWindow(GetDlgItem(h,OPT_ACCOUNT_HINT),!page && !accounts.empty()?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,ITEMS),!page && !accounts.empty()?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,OPT_EMPTY),!page && accounts.empty()?SW_SHOWNA:SW_HIDE);
        set(h,HEADING,names[page]);
        const std::wstring help[]={L"下次打开时自动恢复上次使用的账号。",
            L"提交身份   ·   "+(selected<0?std::wstring(L"本地档案"):wide(display(accounts.at(selected)))),
            L"选择配色即时预览，取消后恢复。   Ctrl+Shift+Y",L"每个账号可独立使用直连、HTTP 或 SOCKS5。",L"本机所有账号共用。选择工具后，点「保存」生效。",
            L"预览主窗口文字和代码，保存后应用到本机所有账号。",
            L"这些本地检查不会联网，也不会更改定时抓取设置。",
            L"仅用于本机当前账号   ·   "+(selected<0?std::wstring(L"本地档案"):wide(display(accounts.at(selected))))};
        set(h,OPT_ABOUT,help[page]);
        InvalidateRect(h,nullptr,TRUE);
    }
    struct FormatChoice {
        int id;
        std::string& current;
        std::span<const fmt::Key> choices;
        std::wstring example(fmt::Key key) const {
            std::tm sample{};
            sample.tm_year=117;sample.tm_mon=9;sample.tm_mday=19;
            sample.tm_hour=14;sample.tm_min=30;sample.tm_sec=45;
            if(id==OPT_DATE)return wide(fmt::date(sample,key));
            if(id==OPT_TIME)return wide(fmt::timeOfDay(sample,key));
            return wide(fmt::hundredths(1234567.89,key));
        }
        HMENU menu() const {
            auto list=CreatePopupMenu();
            for(size_t i=0;i<choices.size();++i)
                AppendMenuW(list,MF_STRING|(choices[i]==current?MF_CHECKED:0),i+1,example(choices[i]).c_str());
            return list;
        }
        void display(HWND h,int command=0) const {
            if(command>0 && size_t(command)<=choices.size())current=choices[command-1];
            set(h,id,example(current));
        }
    };
    FormatChoice format(int id) {
        auto& values=draft.formats;
        if(id==OPT_DATE)return {id,values.date,fmt::dates};
        if(id==OPT_TIME)return {id,values.time,fmt::times};
        return {id,values.number,fmt::numbers};
    }
    void width(HWND h,bool edit) {
        if(edit) {
            auto menu=CreatePopupMenu();
            for(int value:prefs::widths)AppendMenuW(menu,MF_STRING|(value==draft.tabs?MF_CHECKED:0),
                value,std::to_wstring(value).c_str());
            if(int value=popup(h,OPT_WIDTH,menu))draft.tabs=value;
        }
        set(h,OPT_WIDTH,std::to_wstring(draft.tabs)+L" 个空格");
    }
    static prefs::SwitchPolicy switchChoice(HWND h) {
        using Policy=prefs::SwitchPolicy;
        auto choice=IsDlgButtonChecked(h,OPT_SWITCH_BRING)==BST_CHECKED?Policy::bring:
            IsDlgButtonChecked(h,OPT_SWITCH_LEAVE)==BST_CHECKED?Policy::leave:Policy::ask;
        set(h,OPT_SWITCH_HINT,choice==Policy::bring?
            L"从分支列表切换时保留本地修改和未跟踪文件。有覆盖风险时停止切换。":
            choice==Policy::leave?
            L"从分支列表切换时搁置全部更改，包含未跟踪文件。切回原分支后按 Ctrl+H 查看并恢复。":
            L"从分支列表切换时，逐次决定是否带走更改。选择会影响暂存区、工作区和未跟踪文件。");
        return choice;
    }
    bool validate(HWND h) {
        auto policy=switchChoice(h);
        bool custom=IsDlgButtonChecked(h,OPT_CUSTOM)==BST_CHECKED;
        enabled(h,AUTHOR_NAME,custom);enabled(h,AUTHOR_EMAIL,custom);
        showCommitAddress(h,true,page==1);
        draft.underlineLinks=IsDlgButtonChecked(h,OPT_UNDERLINE)==BST_CHECKED;
        draft.showDiffCheckMarks=IsDlgButtonChecked(h,OPT_MARKS)==BST_CHECKED;
        draft.repositoryIndicators=IsDlgButtonChecked(h,OPT_INDICATORS)==BST_CHECKED;
        draft.refreshOnFocus=IsDlgButtonChecked(h,OPT_FOCUS_REFRESH)==BST_CHECKED;
        draft.reopenRepository=IsDlgButtonChecked(h,OPT_REOPEN)==BST_CHECKED;
        draft.autoLfs=IsDlgButtonChecked(h,OPT_AUTO_LFS)==BST_CHECKED;
        draft.alwaysTrees=IsDlgButtonChecked(h,OPT_WORKTREES)==BST_CHECKED;
        draft.absolute=IsDlgButtonChecked(h,OPT_ABSOLUTE)==BST_CHECKED;
        draft.split=IsDlgButtonChecked(h,OPT_SPLIT)==BST_CHECKED;
        try {
            if(!draft.editor.empty() && draft.editor!=preferences.editor && !externalTools.exists(wide(draft.editor)))
                throw std::runtime_error("请在集成页选择可用的编辑器");
            if(optionsUnavailable)throw std::runtime_error("原选项不可读，无法保存");
            if(custom && (text(h,AUTHOR_NAME).empty() || text(h,AUTHOR_EMAIL).empty()))
                throw std::runtime_error("请在 Git 页填写姓名和邮箱");
            auto profile=draft.forAccount(settingsOwner());
            profile.switchPolicy=policy;
            profile.warnLongSummary=IsDlgButtonChecked(h,OPT_SUMMARY_WARN)==BST_CHECKED;
            profile.branch=readField(h,NEW_BRANCH);
            profile.name=custom?readField(h,AUTHOR_NAME):"";
            profile.email=custom?readField(h,AUTHOR_EMAIL):"";
            draft.update(settingsOwner(),profile);
            set(h,OPT_SIGNING,profile.sign?L"签名已开启…":L"提交签名…");
            set(h,INFO,L"");enabled(h,IDOK,true);return true;
        } catch(const std::exception& e) {
            set(h,INFO,wide(e.what()));enabled(h,IDOK,false);return false;
        }
    }
    void init(HWND h) {
        HWND previous=GetDlgItem(h,OPT_SYSTEM);
        for(int i=0;i<count;++i) {
            int x=83+(i%5)*42,y=78+(i/5)*18;
            RECT r{x,y,x+39,y+15};MapDialogRect(h,&r);
            auto chip=CreateWindowExW(0,L"BUTTON",wide(mygh::appearance::styles[i].name).c_str(),
                WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,r.left,r.top,r.right-r.left,r.bottom-r.top,
                h,(HMENU)(INT_PTR)(STYLE_FIRST+i),app,nullptr);
            SetWindowPos(chip,previous,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            previous=chip;
        }
        styleDialog(h);
        for(int id:{HEADING,OPT_SECTION,OPT_SWITCH_SECTION,OPT_SUMMARY_SECTION,TOOL_LABEL,OPT_SHELL_LABEL})send(h,id,WM_SETFONT,(WPARAM)heading);
        for(int id:{COMMIT_EMAIL_WARNING,OPT_SWITCH_HINT,OPT_SUMMARY_NOTE,OPT_INDICATORS_HINT,OPT_INDICATORS_KEY,OPT_REFRESH_HINT,OPT_UNDERLINE_HINT,OPT_MARKS_HINT,TOOL_PATH,OPT_EDITOR_NOTE,OPT_SHELL_NOTE,OPT_ACCOUNT_HINT,OPT_REOPEN_HINT,OPT_ABOUT,OPT_GIT_HINT,OPT_NETWORK_HINT,NETWORK_HINT,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont);
        RECT nav{};GetClientRect(GetDlgItem(h,OPT_NAV),&nav);
        send(h,OPT_NAV,LB_SETITEMHEIGHT,0,std::min(px(h,36),int(nav.bottom/std::size(names))));
        for(auto name:names)send(h,OPT_NAV,LB_ADDSTRING,0,(LPARAM)name);
        send(h,OPT_NAV,LB_SETCURSEL,page);
        int row=px(h,56),height=row*std::min(5,int(accounts.size()));
        send(h,ITEMS,LB_SETITEMHEIGHT,0,row);
        auto list=GetDlgItem(h,ITEMS);
        SetWindowSubclass(list,accountList,1,0);
        auto rect=dialogFieldRect(h,list,0);
        SetWindowPos(list,nullptr,0,0,rect.right-rect.left,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        SetWindowPos(GetDlgItem(h,OPT_ACCOUNT_HINT),nullptr,rect.left,rect.top+height+px(h,12),0,0,
            SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        for(int i=0;i<int(accounts.size());++i) {
            send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)wide(display(accounts.at(i))).c_str());
        }
        auto git=gitSettings();
        set(h,AUTHOR_NAME,wide(git.name));set(h,AUTHOR_EMAIL,wide(git.email));set(h,NEW_BRANCH,wide(git.branch));
        send(h,AUTHOR_NAME,EM_SETCUEBANNER,TRUE,(LPARAM)L"默认使用 Git 的 user.name");
        send(h,AUTHOR_EMAIL,EM_SETCUEBANNER,TRUE,(LPARAM)L"默认使用 Git 的 user.email");
        CheckRadioButton(h,OPT_SWITCH_ASK,OPT_SWITCH_LEAVE,git.switchPolicy==prefs::SwitchPolicy::bring?
            OPT_SWITCH_BRING:git.switchPolicy==prefs::SwitchPolicy::leave?OPT_SWITCH_LEAVE:OPT_SWITCH_ASK);
        CheckDlgButton(h,OPT_SUMMARY_WARN,git.warnLongSummary?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,OPT_CUSTOM,git.custom()?BST_CHECKED:BST_UNCHECKED);
        sampleSize(h,draft.textSize);
        CheckDlgButton(h,OPT_UNDERLINE,draft.underlineLinks?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,OPT_MARKS,draft.showDiffCheckMarks?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,OPT_INDICATORS,draft.repositoryIndicators?BST_CHECKED:BST_UNCHECKED);
        indicatorExample(h);
        CheckDlgButton(h,OPT_FOCUS_REFRESH,draft.refreshOnFocus?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,OPT_REOPEN,draft.reopenRepository?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,OPT_AUTO_LFS,draft.autoLfs?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,OPT_WORKTREES,draft.alwaysTrees?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,OPT_SPLIT,draft.split?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,OPT_ABSOLUTE,draft.absolute?BST_CHECKED:BST_UNCHECKED);
        for(int id:{OPT_DATE,OPT_TIME,OPT_NUMBER}) {
            send(h,id,WM_SETFONT,(WPARAM)smallFont);
            format(id).display(h);
        }
        width(h,false);choose(h,choice);showPage(h,page);validate(h);
    }
};

INT_PTR CALLBACK optionsProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<OptionsForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<OptionsForm*>(l);
        form->init(h);
        SetWindowLongPtrW(h,DWLP_USER,l);
        return TRUE;
    }
    if(!form)return FALSE;
    if(msg==WM_DRAWITEM){form->draw(h,*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}
    if(msg==WM_SETTINGCHANGE || msg==WM_THEMECHANGED) {
        updateTheme(GetParent(h),h,form->draft.theme,form->draft.style);return FALSE;
    }
    if(msg==WM_TIMER && w==12 && form->task.valid() && form->task.wait_for(0s)==std::future_status::ready) {
        auto response=form->task.get();
        KillTimer(h,12);enabled(h,TEST_BUTTON,true);
        set(h,NETWORK_HINT,response.value("ok",false)?L"已连接 GitHub   ·   "+std::to_wstring(response.value("ms",0))+L" ms":
            wide(response.value("error","测试失败")));
        return TRUE;
    }
    if(msg!=WM_COMMAND && msg!=WM_CLOSE)return FALSE;
    int id=msg==WM_CLOSE?IDCANCEL:LOWORD(w);
    if(form->loadingIdentity && (id==AUTHOR_NAME || id==AUTHOR_EMAIL))return TRUE;
    if(id==COMMIT_PROFILES && (form->page==0 || form->page==1)) {
        if(!form->validate(h))return TRUE;
        CommitProfiles editor(form->draft,form->page==0?form->choice:selected);
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(COMMIT_PROFILES_DIALOG),h,CommitProfiles::proc,LPARAM(&editor))==IDOK) {
            auto profile=form->draft.forAccount(settingsOwner());
            form->loadingIdentity=true;
            CheckDlgButton(h,OPT_CUSTOM,profile.custom()?BST_CHECKED:BST_UNCHECKED);
            set(h,AUTHOR_NAME,wide(profile.name));set(h,AUTHOR_EMAIL,wide(profile.email));
            form->loadingIdentity=false;
            if(form->validate(h) && form->draft!=preferences)set(h,INFO,L"请点「保存」应用更改");
        }
        return TRUE;
    }
    if(id==ACCOUNT_REPOS && !form->page) {
        manageAccountRepositories(h,form->choice);return TRUE;
    }
    if(id==STORAGE_INFO) {
        try {
            auto folder=vault::root().parent_path();
            std::wstring help=folder==vault::portableBase()?L"当前使用程序目录下的便携存储。更新时请保留 MyGitHub.data。":
                L"当前使用 Windows 用户目录。要迁到同一用户的程序目录，请退出后将此文件夹复制到程序旁，命名为 MyGitHub.data。";
            MessageBoxW(h,(folder.wstring()+L"\n\n"+help+
                L"\n\n本机文件由 Windows 加密。换电脑或同步到手机，请使用「导出加密 ZIP」或 WebDAV。").c_str(),
                L"存储位置",MB_OK|MB_ICONINFORMATION);
        } catch(...) {set(h,INFO,L"无法确定本机存储目录");}
        return TRUE;
    }
    if(id==OPT_ADD) {
        auto menu=CreatePopupMenu();
        AppendMenuW(menu,MF_STRING,QUICK_LOGIN,L"登录 GitHub.com…");
        AppendMenuW(menu,MF_STRING,NEW_ACCOUNT,L"使用 Token 或 SSH…");
        id=popup(h,OPT_ADD,menu);
        if(!id)return TRUE;
    }
    if(id==OPT_NAV && HIWORD(w)==LBN_SELCHANGE)form->showPage(h,int(send(h,OPT_NAV,LB_GETCURSEL)));
    else if(id==ITEMS && HIWORD(w)==LBN_SELCHANGE)form->choose(h,int(send(h,ITEMS,LB_GETCURSEL)));
    else if(id==TOOL_CHOICE || id==TOOL_BROWSE) {
        externalTools.choose(h,id,form->draft.editor,false);
        externalTools.render(h,form->draft.editor,false);form->validate(h);
    } else if(id==OPT_SHELL) {
        auto menu=CreatePopupMenu();
        for(int i:{0,1})AppendMenuW(menu,MF_STRING|(form->draft.commandPrompt==bool(i)?MF_CHECKED:0),
            i+1,ExternalTools::terminal(i!=0));
        if(int answer=popup(h,OPT_SHELL,menu)) {
            form->draft.commandPrompt=answer==2;
            set(h,OPT_SHELL,ExternalTools::terminal(form->draft.commandPrompt));
        }
    } else if(id==OPT_ACCOUNT) {
        auto menu=CreatePopupMenu();
        for(int i=0;i<int(accounts.size());++i)AppendMenuW(menu,MF_STRING|(i==form->choice?MF_CHECKED:0),i+1,
            menuText(wide(display(accounts[i]))+L"   ·   "+routeName(accounts[i])).c_str());
        if(int result=popup(h,id,menu))form->choose(h,result-1);
    } else if(id==TEST_BUTTON && form->choice>=0 && !form->task.valid()) {
        enabled(h,id,false);set(h,NETWORK_HINT,L"正在连接 GitHub API…");
        form->task=request(probeRoute(accounts.at(form->choice)),{{"op","routeCheck"}});
        SetTimer(h,12,100,nullptr);
    } else if(id>=STYLE_FIRST && id<STYLE_FIRST+OptionsForm::count) {
        form->draft.style=id-STYLE_FIRST;
        updateTheme(GetParent(h),h,form->draft.theme,form->draft.style);
    } else if(id>=OPT_LIGHT && id<=OPT_SYSTEM) {
        form->draft.theme=prefs::Theme(id-OPT_LIGHT);
        updateTheme(GetParent(h),h,form->draft.theme,form->draft.style);
        for(int k=OPT_LIGHT;k<=OPT_SYSTEM;++k)InvalidateRect(GetDlgItem(h,k),nullptr,TRUE);
    } else if(id>=OPT_DATE && id<=OPT_NUMBER) {
        auto field=form->format(id);
        field.display(h,popup(h,id,field.menu()));
    } else if(id==OPT_WIDTH)form->width(h,true);
    else if(id==COMMIT_NOREPLY && form->page==1 && HIWORD(w)==BN_CLICKED) {
        fillCommitAddress(h,true);
        form->validate(h);
    }
    else if(id==OPT_SIGNING) {
        if(!form->validate(h))return TRUE;
        SigningForm signingForm{form->draft.forAccount(settingsOwner()),settingsOwner()};
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(SIGNING_DIALOG),h,SigningForm::window,(LPARAM)&signingForm)==IDOK) {
            form->draft.update(signingForm.owner,signingForm.profile);
            form->validate(h);
        }
    }
    else if((id>=OPT_SWITCH_ASK && id<=OPT_SWITCH_LEAVE) || id==OPT_SUMMARY_WARN)form->validate(h);
    else if(id==OPT_INDICATORS) {
        form->validate(h);form->indicatorExample(h);
    }
    else if(id>=OPT_SIZE_COMPACT && id<=OPT_SIZE_LARGE && HIWORD(w)==BN_CLICKED)
        form->sampleSize(h,12+id-OPT_SIZE_COMPACT);
    else if(id==OPT_UNDERLINE || id==OPT_MARKS) {
        form->validate(h);
        InvalidateRect(GetDlgItem(h,id==OPT_UNDERLINE?OPT_LINK_SAMPLE:OPT_MARKS_SAMPLE),nullptr,FALSE);
    }
    else if(id==OPT_CUSTOM || id==OPT_FOCUS_REFRESH || id==OPT_REOPEN || id==OPT_AUTO_LFS || id==OPT_WORKTREES || id==OPT_SPLIT || id==OPT_ABSOLUTE ||
            ((id==AUTHOR_NAME || id==AUTHOR_EMAIL || id==NEW_BRANCH) && HIWORD(w)==EN_CHANGE))form->validate(h);
    else if(id==IDOK) {
        if(!form->validate(h))return TRUE;
        try {
            auto& draft=form->draft;
            if(draft!=preferences)draft.save(settingsFolder(),preferences);
            if(draft.split!=preferences.split)localView.splitDiff=draft.split;
            preferences=std::move(draft);
        } catch(const std::exception& e){set(h,INFO,wide(e.what()));return TRUE;}
        form->detach(h);EndDialog(h,IDOK);
    } else {
        if(id==ITEMS && HIWORD(w)==LBN_DBLCLK)id=OPT_SWITCH;
        if(id==OPT_EDIT)id=EDIT_ACCOUNT;
        if(id!=IDCANCEL && id!=OPT_SWITCH && id!=EDIT_ACCOUNT && id!=QUICK_LOGIN && id!=NEW_ACCOUNT && id!=ROUTE_CENTER)return FALSE;
        if((id==OPT_SWITCH || id==EDIT_ACCOUNT) && (form->choice<0 || (id==OPT_SWITCH && form->choice==selected)))return TRUE;
        if(id!=IDCANCEL && !optionsUnavailable && (!form->validate(h) || form->draft!=preferences) &&
           MessageBoxW(h,L"放弃尚未保存的选项并继续？",L"选项",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return TRUE;
        form->detach(h);EndDialog(h,id);
    }
    return TRUE;
}

void refreshDisplayFormats(HWND h) {
    listTips.clear();
    desktop.syncLabel(h);
    set(h,LOCAL_CHANGES,L"变更  "+displayCount(desktop.changeCount));
    set(h,STASH_VIEW,L"已搁置的更改    "+displayCount(localView.stashes.size()));
    if(localView.stash)desktop.stashLabels(h);
    else if(localLog) {
        if(localView.comparing()){desktop.comparisonLabels(h);desktop.compareStatus(h);}
        if(localView.commits.multiple())desktop.rangeSummary(h);
        else if(size_t(desktop.cursor)<rows.size()) {
            const auto& row=rows.at(desktop.cursor);
            commitLinks.refreshCredits(h,row);
            localView.summary.when=historyTime(row);
            localView.summary.author=creditCaption(row);
            set(h,LOG_PEOPLE,L"查看提交署名    "+localView.summary.author);
            arrange(h);
        }
    } else {
        desktop.commitLabels(h);
        changeList.rebuild(h,false);
        refreshDiffHeader(h);
    }
}
int openPreferences(HWND h,int& account,int page) {
    OptionsForm form;
    form.page=page;
    bool reopen=preferences.reopenRepository;
    auto originalFormats=preferences.formats;
    bool absolute=preferences.absolute;
    bool underline=preferences.underlineLinks,marks=preferences.showDiffCheckMarks;
    int width=preferences.tabs,oldSize=preferences.textSize;
    bool split=localView.splitDiff;
    int action=int(DialogBoxParamW(app,MAKEINTRESOURCEW(OPTIONS_DIALOG),h,optionsProc,(LPARAM)&form));
    updateTheme(h,nullptr,preferences.theme,preferences.style);
    account=form.choice;
    if(action==IDOK) {
#ifndef MYGH_SCREEN_FIXTURE
        if(reopen!=preferences.reopenRepository)rememberAccount(h,selected,localMode?desktop.checkout:Json(nullptr));
#endif
        if(oldSize!=preferences.textSize) {
            listTips.clear();
            patchView.transition.frame.reset();
            fonts(h,false);
            patchView.measure(h);
            patchView.extent(h);
            compareSearch.resizeRows(h);
        }
        if(oldSize!=preferences.textSize || underline!=preferences.underlineLinks) {
            reader.repaint(h);
            commitLinks.format(h);
        }
        if(marks!=preferences.showDiffCheckMarks) {
            patchView.transition.frame.reset();
            patchView.hotGroup=-1;
            patchView.extent(h);
        }
        desktop.applyIdentity(h);
        if(localMode && (originalFormats!=preferences.formats || absolute!=preferences.absolute))refreshDisplayFormats(h);
        else if(localMode)desktop.suggest(h);
        if(localMode && (width!=preferences.tabs || split!=localView.splitDiff))patchView.retab(h);
        arrange(h);
        RedrawWindow(h,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
    return action;
}
