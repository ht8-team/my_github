#include "windows_focus_refresh.inc"
struct ToolsDriver {
    int step=0;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"External tool UI check failed at "<<line<<std::endl;std::exit(247);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<ToolsDriver*>(GetPropW(owner,L"ToolsDriver"));
        if(!self)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !IsWindowVisible(GetDlgItem(h,TOOL_CHOICE)))return;
        if(self->step==0 && GetDlgItem(h,OPT_NAV)) {
            auto state=reinterpret_cast<OptionsForm*>(GetWindowLongPtrW(h,DWLP_USER));
            require(state && state->page==4 && send(h,OPT_NAV,LB_GETCURSEL)==4 &&
                text(h,OPT_SHELL)==L"Windows PowerShell" && snapshot(h,L"options-tools"),__LINE__);
            send(h,OPT_NAV,LB_SETCURSEL,6);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(OPT_NAV,LBN_SELCHANGE),(LPARAM)GetDlgItem(h,OPT_NAV));
            require(state->page==6 && IsWindowVisible(GetDlgItem(h,OPT_FOCUS_REFRESH)),__LINE__);
            send(h,OPT_FOCUS_REFRESH,BM_CLICK);
            require(!state->draft.refreshOnFocus && preferences.refreshOnFocus,__LINE__);
            state->draft.commandPrompt=true;
            state->draft.editor="C:\\does-not-exist\\gone.exe";
            require(!state->validate(h) && !IsWindowEnabled(GetDlgItem(h,IDOK)),__LINE__);
            ++self->step;send(h,IDCANCEL,BM_CLICK);
        } else if(self->step==1 && GetDlgItem(h,TOOL_TARGET)) {
            auto state=reinterpret_cast<OpenWith*>(GetWindowLongPtrW(h,DWLP_USER));
            require(state && state->target==std::filesystem::absolute("clean-desktop"),__LINE__);
            state->choice=utfPath(externalTools.editors.at(1).program);
            require(externalTools.render(h,state->choice,true) && snapshot(h,L"open-with"),__LINE__);
            ++self->step;send(h,IDOK,BM_CLICK);
        } else if(self->step==2 && GetDlgItem(h,TOOL_TARGET)) {
            require(!IsWindowEnabled(GetDlgItem(h,IDOK)) && snapshot(h,L"open-with-missing"),__LINE__);
            ++self->step;send(h,IDCANCEL,BM_CLICK);
        }
    }
};
template<class Settle>
void toolsWindows(HWND h,Settle settle) {
    ToolsDriver driver;
    auto require=ToolsDriver::require;
    auto root=std::filesystem::absolute("clean-desktop");
    auto original=preferences;
    require(SetPropW(h,L"ToolsDriver",&driver) && SetTimer(h,95,40,ToolsDriver::tick),__LINE__);
    send(h,TOOL_SETTINGS,BM_CLICK);
    require(driver.step==1 && preferences==original,__LINE__);
    auto key=[&](int key,bool shift,bool alt,int expected) {
        BYTE before[256]{},keys[256]{};
        keys[VK_CONTROL]=0x80;keys[VK_SHIFT]=shift?0x80:0;keys[VK_MENU]=alt?0x80:0;
        require(GetKeyboardState(before) && SetKeyboardState(keys),__LINE__);
        send(h,LOCAL_SUMMARY,alt?WM_SYSKEYDOWN:WM_KEYDOWN,key);
        require(SetKeyboardState(before)!=FALSE,__LINE__);
        MSG message{};
        require(PeekMessageW(&message,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && message.wParam==expected,__LINE__);
        if(expected==TOOL_EDITOR || expected==TOOL_ONCE || expected==TOOL_SHELL)DispatchMessageW(&message);
    };
    key('U',true,false,BRANCH_UPDATE);key('Y',true,false,APP_APPEARANCE);
    key('T',true,false,GIT_FETCH);key('F',true,false,LIB_REVEAL);
    key('P',true,false,GIT_PULL);key('P',false,false,GIT_PUSH);
    key(VK_OEM_3,false,false,TOOL_SHELL);
    require(externalTools.captured.directory==root && externalTools.captured.command.ends_with(L"-NoProfile"),__LINE__);
    key('A',true,true,TOOL_ONCE);
    require(driver.step==2 && preferences==original && externalTools.captured.program==externalTools.editors[1].program,__LINE__);
    externalTools.captured={};
    auto saved=std::exchange(externalTools.editors,{});
    send(h,TOOL_EDITOR,BM_CLICK);
    require(driver.step==3 && externalTools.captured.program.empty(),__LINE__);
    externalTools.editors=std::move(saved);
    KillTimer(h,95);RemovePropW(h,L"ToolsDriver");
    key('A',true,false,TOOL_EDITOR);
    require(externalTools.captured.program==externalTools.editors.front().program &&
        externalTools.captured.command.ends_with(integrations::quotedPath(root)),__LINE__);
    auto tick=[&] {
        SendMessageW(h,WM_TIMER,1,0);
        for(int i=0;i<500 && (focusRefresh.pending || focusRefresh.worker.valid() || desktop.task.valid());++i) {
            Sleep(10);SendMessageW(h,WM_TIMER,1,0);
        }
        require(!focusRefresh.pending && !focusRefresh.worker.valid() && !desktop.task.valid(),__LINE__);
    };
    require(desktop.checkout.is_object() && preferences.refreshOnFocus,__LINE__);
    auto marker=root/L"from external editor.txt";
    require(!std::filesystem::exists(marker),__LINE__);
    SendMessageW(h,WM_ACTIVATEAPP,FALSE,0);
    std::ofstream(marker)<<"editor fixture";
    SendMessageW(h,WM_ACTIVATEAPP,TRUE,0);tick();
    require(rows.size()==1 && rows.front().at("path")=="from external editor.txt",__LINE__);
    auto target=fileTarget(ITEMS,0);
    require(target.valid() && target.available(),__LINE__);
    for(auto name:{"../notes.txt","/notes.txt","bad:stream.txt","a/COM1.txt","nul.txt","c/.git/key.txt",
                   "a/aux .jpg","a/LPT².wav","b./photo.jpg","copy\\dir.txt","x/../real.txt"})
        require(!workspaceFile(desktop.path,Json{{"path",name}},FileTarget::View::Changes).valid(),__LINE__);
    auto originalEditor=preferences.editor;
    externalTools.document.clear();
    target.perform(h,FILE_DEFAULT_APP);
    require(externalTools.document==marker && preferences.editor==originalEditor,__LINE__);
    externalTools.document.clear();
    fileActivationWindows(h,ITEMS,true);
    target.perform(h,FILE_EDITOR);
    require(externalTools.captured.command.ends_with(integrations::quotedPath(marker)),__LINE__);
    require(std::filesystem::remove(marker),__LINE__);
    externalTools.captured={};target.perform(h,FILE_EDITOR);
    target.perform(h,FILE_DEFAULT_APP);
    require(externalTools.captured.program.empty() && externalTools.document.empty(),__LINE__);
    require(std::filesystem::create_directory(marker),__LINE__);
    target.perform(h,FILE_DEFAULT_APP);
    require(externalTools.document.empty() && std::filesystem::remove(marker),__LINE__);
    desktop.command(h,RELOAD,0);
    require(settle() && rows.empty(),__LINE__);
    focusRefreshWindows(h,root,tick,settle);
}
