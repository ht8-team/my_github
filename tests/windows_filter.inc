// Run the production commit dialog twice: leave once to review the entire
// selection, then submit with two of the three chosen rows out of view.
struct FilterCommit {
    bool review,seen=false;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<FilterCommit*>(GetPropW(owner,L"FilterCommit"));
        if(!driver)return;
        if(GetTickCount64()>driver->deadline)std::exit(249);
        auto dialog=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dialog || dialog==owner || !IsWindowVisible(dialog) || !GetDlgItem(dialog,BODY_INPUT))return;
        auto note=text(dialog,BODY_INPUT);
        if(!IsWindowVisible(GetDlgItem(dialog,CF_REVIEW)) || !IsWindowEnabled(GetDlgItem(dialog,IDOK)) ||
           text(dialog,HEADING).find(L"main")==note.npos || text(dialog,HEADING).find(L"3 项待提交")==note.npos ||
           note.find(L"包含 2 项筛选外")==note.npos || note.find(L"[筛选外]  README.md  ·  暂存版本")==note.npos ||
           note.find(L"[筛选外]  src/cache.cpp")==note.npos || note.find(L"仅选 1 / 2 行")==note.npos ||
           note.find(L"src/palette.hpp")==note.npos || note.find(L"old.cpp")!=note.npos ||
           note.find(L"使用说明")!=note.npos || !snapshot(dialog,L"filter-confirm"))std::exit(250);
        driver->seen=true;
        send(dialog,driver->review?CF_REVIEW:IDOK,BM_CLICK);
    }
};
int filterWindows(HWND h,bool night) {
    auto settle=[&] {
        for(int i=0;i<500 && desktop.task.valid();++i){Sleep(10);desktop.poll(h);}
        return !desktop.task.valid();
    };
    auto fail=[&](int line) {
        std::cerr<<"Filter check at "<<line<<" failed. Cursor "<<desktop.cursor<<", rows "<<rows.size()
            <<", shown "<<changeList.indices.size()<<", hidden "<<changeList.hidden<<", chosen "<<localView.selection
            <<", selected lines "<<patchView.checked<<"/"<<patchView.total<<std::endl;
        return 248;
    };
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto command=[&](int id){SendMessageW(h,WM_COMMAND,id,0);};
    auto query=[&](const wchar_t* term){set(h,CF_QUERY,term);};
    auto current=[&](std::string_view name) {
        return desktop.cursor>=0 && rows.at(desktop.cursor).value("path","")==name &&
            desktop.cursor==changeList.source(int(send(h,ITEMS,LB_GETCURSEL)));
    };
    auto submit=[&](bool review) {
        FilterCommit driver{review};
        if(!SetPropW(h,L"FilterCommit",&driver) || !SetTimer(h,94,40,FilterCommit::tick))return false;
        send(h,LOCAL_COMMIT,BM_CLICK);
        KillTimer(h,94);RemovePropW(h,L"FilterCommit");
        return driver.seen && settle();
    };
    desktop.open(h,night?"filter-dark":"filter-light");
    if(!settle() || localLog || changeList.open || rows.size()!=6 || localView.selection!=1)return fail(__LINE__);
    auto original=desktop.version;
    BYTE originalKeys[256]{},ctrl[256]{};
    if(!GetKeyboardState(originalKeys))return fail(__LINE__);
    ctrl[VK_CONTROL]=0x80;
    if(!SetKeyboardState(ctrl))return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,'L');
    if(!SetKeyboardState(originalKeys))return fail(__LINE__);
    auto& list=changeList;
    auto key=[&](int code,int modifier=0) {
        BYTE state[256]{};
        if(modifier)state[modifier]=0x80;
        if(!SetKeyboardState(state))return false;
        send(h,ITEMS,WM_KEYDOWN,code);
        return SetKeyboardState(originalKeys)!=FALSE;
    };
    auto click=[&](int row,int modifier,int x=52) {
        RECT r{};
        if(send(h,ITEMS,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR)return false;
        auto point=MAKELPARAM(px(h,x),(r.top+r.bottom)/2);
        send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON|modifier,point);
        send(h,ITEMS,WM_LBUTTONUP,0,point);
        return true;
    };
    auto copied=[&](const std::wstring& expected) {
        if(!OpenClipboard(h))return false;
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
        bool match=value && expected==value;
        if(value)GlobalUnlock(memory);
        CloseClipboard();return match;
    };
    if(!visible(CF_QUERY) || list.counts[CF_MODIFIED-CF_INCLUDED]!=3 || list.counts[CF_NEW-CF_INCLUDED]!=2 ||
       list.counts[CF_STAGED-CF_INCLUDED]!=1 || list.counts[CF_DELETED-CF_INCLUDED]!=1)return fail(__LINE__);
    // Use real child controls, not direct filter commands. The popup must
    // never change the index or discard a selection outside the projection.
    RECT originalField{};GetWindowRect(GetDlgItem(h,CF_QUERY),&originalField);
    SetFocus(GetDlgItem(h,CF_QUERY));
    BYTE alt[256]{};alt[VK_MENU]=0x80;
    if(!SetKeyboardState(alt))return fail(__LINE__);
    send(h,CF_QUERY,WM_SYSKEYDOWN,VK_DOWN);
    if(!SetKeyboardState(originalKeys))return fail(__LINE__);
    auto panel=filterPanel.panel;
    if(!filterPanel.open() || GetFocus()!=GetDlgItem(panel,CF_INCLUDED) ||
       IsWindowEnabled(GetDlgItem(panel,CF_CLEAR)) || text(panel,CF_MODIFIED)!=L"修改文件 (3)" ||
       text(panel,CF_STAGED)!=L"已暂存版本 (1)" || !snapshot(h,L"filter-options"))return fail(__LINE__);
    send(panel,CF_INCLUDED,WM_KEYDOWN,VK_END);
    if(GetFocus()!=GetDlgItem(panel,IDCANCEL))return fail(__LINE__);
    send(panel,IDCANCEL,WM_KEYDOWN,VK_UP);
    if(GetFocus()!=GetDlgItem(panel,CF_WORKTREE))return fail(__LINE__);
    send(panel,CF_WORKTREE,WM_KEYDOWN,VK_ESCAPE);
    if(filterPanel.open() || GetFocus()!=GetDlgItem(h,CF_QUERY) || list.active())return fail(__LINE__);
    query(L"src/");
    if(!settle())return fail(__LINE__);
    send(h,CF_OPTIONS,BM_CLICK);
    if(!filterPanel.open() || text(panel,CF_NEW)!=L"新增文件 (1)" ||
       text(panel,CF_STAGED)!=L"已暂存版本 (0)")return fail(__LINE__);
    send(panel,CF_INCLUDED,WM_KEYDOWN,VK_DOWN);
    send(panel,CF_EXCLUDED,WM_KEYDOWN,VK_RETURN);
    if(!settle() || filterPanel.open() || list.inclusion!=CF_EXCLUDED || list.indices.size()!=3 ||
       GetFocus()!=GetDlgItem(h,CF_QUERY))return fail(__LINE__);
    send(h,CF_OPTIONS,WM_KEYDOWN,VK_DOWN);
    if(!filterPanel.open() || GetFocus()!=GetDlgItem(panel,CF_EXCLUDED))return fail(__LINE__);
    send(panel,CF_NEW,BM_CLICK);
    if(!settle() || !current("src/palette.hpp"))return fail(__LINE__);
    send(h,CF_OPTIONS,BM_CLICK);
    send(panel,CF_WORKTREE,BM_CLICK);
    RECT combinedField{};GetWindowRect(GetDlgItem(h,CF_QUERY),&combinedField);
    if(!settle() || !EqualRect(&originalField,&combinedField) || list.groups()!=3 || list.hidden!=1 ||
       !current("src/palette.hpp") || !snapshot(h,L"filter-three"))return fail(__LINE__);
    RECT clear{};GetWindowRect(GetDlgItem(h,CF_PATH_CLEAR),&clear);
    MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&clear),2);
    auto frame=inputBounds(h,GetDlgItem(h,CF_QUERY));
    if(clear.left<=frame.left || clear.right>=frame.right || clear.top<=frame.top || clear.bottom>=frame.bottom ||
       !IsWindowEnabled(GetDlgItem(h,CF_PATH_CLEAR)))return fail(__LINE__);
    SetFocus(GetDlgItem(h,CF_OPTIONS));
    send(h,CF_OPTIONS,WM_KEYDOWN,VK_F1);
    if(!listTips.visible || listTips.content.find(L"未勾选 · 新增 · 工作区")==std::wstring::npos)return fail(__LINE__);
    send(h,CF_OPTIONS,WM_KEYDOWN,VK_ESCAPE);
    if(listTips.visible || list.groups()!=3 || list.query!=L"src/")return fail(__LINE__);
    send(h,CF_OPTIONS,BM_CLICK);
    if(!filterPanel.open() || IsDlgButtonChecked(panel,CF_NEW)!=BST_CHECKED ||
       IsDlgButtonChecked(panel,CF_WORKTREE)!=BST_CHECKED || IsDlgButtonChecked(panel,CF_EXCLUDED)!=BST_CHECKED ||
       text(panel,CF_MODIFIED)!=L"修改文件 (1)" || !snapshot(h,L"filter-options-combined"))return fail(__LINE__);
    send(panel,CF_STAGED,BM_CLICK);
    if(!settle() || list.layer!=CF_STAGED || !list.emptyResult() || !visible(CF_RELAX) ||
       list.relaxId!=CF_STAGED || list.relaxCount!=1 || text(h,CF_RELAX)!=L"移除「暂存」筛选 · 显示 1 项" ||
       !snapshot(h,L"filter-options-empty"))return fail(__LINE__);
    // No single removal can fix this combination. An empty-to-empty
    // transition must hide the old action without loading any file.
    query(L"missing.txt");
    if(!settle() || visible(CF_RELAX) || list.relaxId || !list.emptyResult() || !visible(CF_RESET))return fail(__LINE__);
    command(CF_RELAX);
    if(list.groups()!=3 || list.query!=L"missing.txt" || !patchView.lines.empty())return fail(__LINE__);
    query(L"src/");
    if(!visible(CF_RELAX) || !(send(h,CF_RELAX,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE))return fail(__LINE__);
    SetFocus(GetDlgItem(h,CF_RELAX));send(h,CF_RELAX,WM_KEYDOWN,VK_RETURN);
    if(!settle() || list.layer || list.groups()!=2 || list.query!=L"src/" || list.indices.size()!=1 ||
       !current("src/palette.hpp") || visible(CF_RELAX) || GetFocus()!=GetDlgItem(h,CF_QUERY))return fail(__LINE__);
    query(L"cache.cpp");
    if(!settle() || list.relaxId!=CF_NEW || list.relaxCount!=1 || !visible(CF_RELAX))return fail(__LINE__);
    query(L"missing.txt");
    if(!settle() || list.relaxId!=CF_PATH_CLEAR || list.relaxCount!=2 ||
       text(h,CF_RELAX)!=L"清空路径 · 显示 2 项" || !snapshot(h,L"filter-relax-path"))return fail(__LINE__);
    send(h,CF_RELAX,BM_CLICK);
    if(!settle() || list.indices.size()!=2 || list.groups()!=2 || !list.query.empty() ||
       list.hidden!=1 || list.kind!=CF_NEW || list.inclusion!=CF_EXCLUDED || desktop.version!=original ||
       IsWindowEnabled(GetDlgItem(h,CF_PATH_CLEAR)) || !snapshot(h,L"filter-path-cleared"))return fail(__LINE__);
    query(L"src/");command(CF_STAGED);
    if(!settle() || !list.emptyResult() || list.relaxId!=CF_STAGED)return fail(__LINE__);
    send(h,CF_OPTIONS,BM_CLICK);
    send(panel,CF_CLEAR,BM_CLICK);
    if(!settle() || filterPanel.open() || list.active() || !list.open || list.indices.size()!=6 ||
       localView.selection!=1 || desktop.version!=original || !text(h,CF_QUERY).empty())return fail(__LINE__);
    send(h,CF_OPTIONS,BM_CLICK);
    SendMessageW(h,WM_CANCELMODE,0,0);
    if(filterPanel.open())return fail(__LINE__);
    send(h,CF_OPTIONS,BM_CLICK);
    SetFocus(GetDlgItem(h,ITEMS));
    if(filterPanel.open() || GetFocus()!=GetDlgItem(h,ITEMS))return fail(__LINE__);
    SetFocus(GetDlgItem(h,CF_QUERY));
    query(L"p");
    if(!settle() || list.indices.size()!=3 || fileTarget(ITEMS,0).relative.filename()!=L"palette.hpp")return fail(__LINE__);
    query(L"CcH");
    ChangeList::Spans spans;
    if(!settle() || !current("src/cache.cpp") || list.indices.size()!=1 ||
       !list.rank(L"src/cache.cpp",&spans) || spans!=ChangeList::Spans{{4,5},{6,8}} ||
       !snapshot(h,L"filter-fuzzy"))return fail(__LINE__);
    query(L"README");
    if(!key('A',VK_CONTROL) || !settle() || list.marked.size()!=2 || localView.selection!=1 ||
       !key('C',VK_CONTROL) || !copied(L"README.md") || !patchView.lines.empty() ||
       visible(PATCH_VIEW) || visible(LOCAL_STAGE) || visible(LOCAL_HUNK))return fail(__LINE__);
    command(LOCAL_STAGE);
    if(desktop.task.valid() || !key(VK_SPACE) || localView.selection || !key(VK_RETURN) ||
       localView.selection!=1 || !list.multiple() || desktop.version!=original)return fail(__LINE__);
    command(CF_WORKTREE);
    if(!settle() || list.indices.size()!=1 || !current("README.md") || list.eligible || !list.hidden ||
       patchView.preview.find("+local notes")==std::string::npos)return fail(__LINE__);
    command(CF_STAGED);
    if(!settle() || list.indices.size()!=1 || !list.all() || !current("README.md") ||
       patchView.preview.find("+staged notes")==std::string::npos)return fail(__LINE__);
    auto menu=list.menu();
    bool checked=(GetMenuState(menu,CF_STAGED,MF_BYCOMMAND)&MF_CHECKED)!=0;
    DestroyMenu(menu);
    if(!checked)return fail(__LINE__);
    send(h,CF_PATH_CLEAR,BM_CLICK);
    if(!settle() || list.layer!=CF_STAGED || !list.query.empty() || !text(h,CF_QUERY).empty() ||
       list.indices.size()!=1 || !current("README.md") || GetFocus()!=GetDlgItem(h,CF_QUERY) ||
       localView.selection!=1 || desktop.version!=original)return fail(__LINE__);
    command(CF_CLEAR);
    std::cout<<"PASS filter recovery: path only, single condition counts, stale action, keyboard and hidden choices"<<std::endl;
    query(L"使用");query(L"SRC\\");command(MENU_VIEW);
    if(!desktop.previewQueued || desktop.deferred!=MENU_VIEW)return fail(__LINE__);
    MSG menuMessage{};
    if(!settle() || !PeekMessageW(&menuMessage,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) ||
       LOWORD(menuMessage.wParam)!=MENU_VIEW || desktop.deferred || !current("src/cache.cpp") ||
       patchView.preview.find("refreshCache")==std::string::npos)return fail(__LINE__);
    query(L"使用");query(L"SRC\\");query(L"not-a-file");
    if(!settle() || visible(PATCH_VIEW) || visible(LOCAL_INFO) || visible(LOCAL_STAGE) ||
       visible(PIC_VIEW) || !visible(CF_RESET) || !visible(CF_REVIEW) || !list.emptyResult() ||
       visible(CF_RELAX) || !patchView.lines.empty() || desktop.cursor!=-1 || !snapshot(h,L"filter-empty"))return fail(__LINE__);
    send(h,CF_RESET,BM_CLICK);
    query(L"使用");
    if(!settle() || !current("docs/使用说明.md") || list.indices.size()!=1)return fail(__LINE__);
    if(ListTips::describe(ITEMS,0).find(L"docs/使用说明.md")!=0 || !ListTips::describe(ITEMS,1).empty())
        return fail(__LINE__);
    query(L"SRC\\");
    if(!settle() || list.indices.size()!=3 || !current("src/cache.cpp") ||
       fileTarget(ITEMS,0).relative.native()!=L"src\\cache.cpp" || !visible(CF_REVIEW))return fail(__LINE__);
    if(!click(2,MK_CONTROL) || list.marked!=std::set<int>{0,2} || localView.selection!=1 ||
       !key('C',VK_CONTROL) || !copied(L"src\\cache.cpp\r\nsrc\\palette.hpp"))return fail(__LINE__);
    auto batch=FileBatch::current();
    auto focus=fileTarget(ITEMS,0);
    auto groupMenu=batch.menu(nullptr,&focus);
    auto single=GetSubMenu(groupMenu,GetMenuItemCount(groupMenu)-1);
    if(!single || GetMenuState(single,FILE_EDITOR,MF_BYCOMMAND)!=MF_ENABLED ||
       !(GetMenuState(single,FILE_DEFAULT_APP,MF_BYCOMMAND)&MF_GRAYED))return fail(__LINE__);
    bool batchCommands=GetMenuState(groupMenu,FILE_INCLUDE,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(groupMenu,FILE_EXCLUDE,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(groupMenu,FILE_COPY_FULL,MF_BYCOMMAND)==MF_ENABLED;
    DestroyMenu(groupMenu);
    batch.perform(h,FILE_COPY_FULL);
    auto root=std::filesystem::absolute(wide(desktop.path)).lexically_normal();
    if(!batchCommands || !copied((root/L"src\\cache.cpp").native()+L"\r\n"+(root/L"src\\palette.hpp").native()))return fail(__LINE__);
    batch.perform(h,FILE_INCLUDE);
    if(localView.selection!=3 || list.hidden!=1 || text(h,STATUS)!=Desktop::markedHint ||
       text(h,PICK_ALL).find(L"已勾选 3")==std::wstring::npos || !snapshot(h,L"changes-multiple"))return fail(__LINE__);
    batch.perform(h,FILE_EXCLUDE);
    if(localView.selection!=1 || list.hidden!=1 || !click(0,MK_CONTROL) || list.multiple() ||
       !settle() || !current("src/palette.hpp") || !visible(PATCH_VIEW))return fail(__LINE__);
    if(!click(0,MK_SHIFT) || list.marked.size()!=3 || !key(VK_DOWN,VK_SHIFT) ||
       list.marked!=std::set<int>{1,2} || !key(VK_ESCAPE) || list.multiple() ||
       !settle() || !current("src/old.cpp") || text(h,STATUS)==Desktop::markedHint || !list.open)return fail(__LINE__);
    if(!key('A',VK_CONTROL) || list.marked.size()!=3 || !click(1,0,13) || list.checked!=1 ||
       !list.multiple() || !click(1,0,13) || list.checked || !click(0,0) ||
       !settle() || list.multiple() || !current("src/cache.cpp"))return fail(__LINE__);
    send(h,PICK_ALL,BM_CLICK);
    if(!list.all() || localView.selection!=4 || list.hidden!=1)return fail(__LINE__);
    send(h,PICK_ALL,BM_CLICK);
    if(list.checked || localView.selection!=1 || list.hidden!=1)return fail(__LINE__);
    send(h,PICK_ALL,BM_CLICK);
    command(CF_DELETED);
    if(!settle() || list.indices.size()!=1 || !current("src/old.cpp"))return fail(__LINE__);
    send(h,ITEMS,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(13,10));
    if(localView.selection!=3 || list.checked || list.hidden!=3)return fail(__LINE__);
    command(CF_MODIFIED);
    if(!settle() || !current("src/cache.cpp") || patchView.checked!=2 || !list.all())return fail(__LINE__);
    auto skipDebugLine=[&] {
        for(size_t i=0;i<patchView.lines.size();++i)if(patchView.lines[i].key==3) {
            if(!patchView.changeRange(int(i),int(i),false))return false;
            desktop.linesChanged(h);
            return list.partial && !list.all() && patchView.checked==1;
        }
        return false;
    };
    if(!skipDebugLine())return fail(__LINE__);
    if(!key(VK_SPACE) || patchView.checked || list.partial || list.checked ||
       !key(VK_RETURN) || patchView.checked!=2 || !list.all())return fail(__LINE__);
    if(!skipDebugLine())return fail(__LINE__);
    command(CF_MODIFIED);
    set(h,LOCAL_SUMMARY,L"缓存仓库列表并添加配色");
    if(!settle() || list.indices.size()!=3 || !list.partial || !snapshot(h,L"filter-path"))return fail(__LINE__);
    if(!click(2,MK_CONTROL) || !list.partial || !list.multiple() || localView.selection!=3 ||
       !snapshot(h,L"changes-multiple-lines"))return fail(__LINE__);
    command(CF_NEW);
    if(!settle() || !current("src/palette.hpp") || list.hidden!=2 || list.checked!=1 ||
       desktop.version!=original || !snapshot(h,L"filter-combined"))return fail(__LINE__);
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"filter-compact"))return fail(__LINE__);
    auto draft=text(h,LOCAL_SUMMARY);
    auto chosen=rows;
    query(L"cache.cpp");
    if(!settle() || !list.emptyResult() || list.relaxId!=CF_NEW || list.relaxCount!=1 ||
       list.hidden!=3 || !snapshot(h,L"filter-relax-compact"))return fail(__LINE__);
    OptionDriver{OPT_SIZE_LARGE}.run(h,5);
    RECT actions[2]{};
    for(int i=0;i<2;++i) {
        int id=i?CF_RESET:CF_RELAX;
        GetWindowRect(GetDlgItem(h,id),&actions[i]);
        auto dc=GetDC(h);
        int measured=labelWidth(dc,text(h,id),uiFonts(h).compactFont);
        ReleaseDC(h,dc);
        if(actions[i].right-actions[i].left<measured+px(h,20))return fail(__LINE__);
    }
    if(actions[0].right>=actions[1].left || preferences.textSize!=14 ||
       !snapshot(h,L"filter-relax-large"))return fail(__LINE__);
    OptionDriver{OPT_SIZE_STANDARD}.run(h,5);
    send(h,CF_RELAX,BM_CLICK);
    if(!settle() || !current("src/cache.cpp") || !list.partial || patchView.checked!=1 ||
       list.kind || list.query!=L"cache.cpp" || localView.selection!=3 || rows!=chosen ||
       text(h,LOCAL_SUMMARY)!=draft || desktop.version!=original)return fail(__LINE__);
    query(L"SRC\\");command(CF_NEW);
    if(!settle() || !current("src/palette.hpp") || list.hidden!=2)return fail(__LINE__);
    send(h,CF_OPTIONS,BM_CLICK);
    if(!filterPanel.open() || !snapshot(h,L"filter-options-compact"))return fail(__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    if(filterPanel.open() || !submit(true) || desktop.version!=original || list.inclusion!=CF_INCLUDED || list.hidden ||
       list.indices.size()!=3 || !list.partial || !text(h,CF_QUERY).empty() ||
       !snapshot(h,L"filter-included"))return fail(__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || !localLog || visible(CF_QUERY) || visible(CF_REVIEW))return fail(__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    if(!settle() || !list.partial || list.indices.size()!=3 || !visible(CF_QUERY))return fail(__LINE__);
    command(CF_EXCLUDED);
    if(!settle() || list.hidden!=3 || list.indices.size()!=3)return fail(__LINE__);
    send(h,CF_REVIEW,BM_CLICK);
    if(!settle() || list.hidden || list.indices.size()!=3 || list.inclusion!=CF_INCLUDED)return fail(__LINE__);
    send(h,CF_QUERY,WM_KEYDOWN,VK_ESCAPE);
    if(!settle() || list.active() || !list.open || list.indices.size()!=6)return fail(__LINE__);
    send(h,CF_QUERY,WM_KEYDOWN,VK_ESCAPE);
    if(list.open || visible(CF_QUERY))return fail(__LINE__);
    send(h,CF_TOGGLE_BAR,BM_CLICK);
    query(L"palette");
    if(!settle() || list.hidden!=2 || !submit(false) || desktop.version.at("head")==original.at("head") ||
       !list.emptyResult() || !visible(CF_RESET))return fail(__LINE__);
    // Exercise the mapped staging command after the commit, when the only
    // visible item is not the first row in the complete worktree.
    query(L"cch");
    if(!settle() || !current("src/cache.cpp") || desktop.cursor<=0 || list.indices.size()!=1)return fail(__LINE__);
    send(h,LOCAL_STAGE,BM_CLICK);
    if(!settle() || !current("src/cache.cpp") || !rows.at(desktop.cursor).value("staged",false) ||
       desktop.staged!=1 || patchView.preview.find("debugCache")==std::string::npos)return fail(__LINE__);
    command(CF_WORKTREE);
    if(!settle() || !list.emptyResult() || IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)))return fail(__LINE__);
    command(CF_STAGED);
    if(!settle() || !current("src/cache.cpp") || !list.all())return fail(__LINE__);
    send(h,LOCAL_STAGE,BM_CLICK);
    if(!settle() || desktop.staged || !list.emptyResult() || !visible(CF_RESET))return fail(__LINE__);
    return 0;
}
