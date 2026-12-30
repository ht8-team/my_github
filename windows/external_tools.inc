// Editor selection is local to Windows. A one-time choice never changes the
// preferences draft, and no GitHub profile is needed to open a workspace.
namespace fswin=std::filesystem;
std::wstring menuText(std::wstring name);
struct ExternalTools {
    std::vector<integrations::Editor> editors;
#ifdef MYGH_SCREEN_FIXTURE
    integrations::Launch captured;
    fswin::path document;
#endif
    void scan() {
#ifndef MYGH_SCREEN_FIXTURE
        editors=integrations::detect();
#endif
    }
    integrations::Editor selectedEditor(const std::string& path) const {
        return integrations::resolve(editors,wide(path));
    }
    std::wstring editorCaption() const {
        auto editor=selectedEditor(preferences.editor);
        return editor.name.empty()?L"选择编辑器…":L"在 "+editor.name+L" 中打开";
    }
    static const wchar_t* terminal(bool cmd){return cmd?L"命令提示符":L"Windows PowerShell";}
    bool exists(const fswin::path& path) const {
#ifdef MYGH_SCREEN_FIXTURE
        for(auto& editor:editors)if(editor.program==path)return true;
#endif
        return integrations::installed(path);
    }
    bool render(HWND h,const std::string& choice,bool once) const {
        auto editor=selectedEditor(choice);
        auto valid=exists(editor.program);
        auto title=editor.name.empty()?L"未找到编辑器":editor.name;
        if(choice.empty() && !once)title=L"自动检测    ·    "+title;
        set(h,TOOL_CHOICE,title);
        set(h,TOOL_PATH,editor.program.empty()?L"可点「浏览…」选择已安装的编辑器。":editor.program.wstring());
        set(h,once?INFO:OPT_EDITOR_NOTE,valid?(once?L"仅用于这一次打开，默认编辑器保持不变。":
            L"按 Ctrl+Shift+A 打开仓库。也可以右键单击文件，在编辑器中打开。"):
            editor.program.empty()?L"请选择支持打开文件夹的本地 .exe 程序。":L"找不到此程序。请重新选择，或改用自动检测。");
        if(once)enabled(h,IDOK,valid);
        return valid;
    }
    bool choose(HWND h,int id,std::string& choice,bool once) {
        scan();
        if(id==TOOL_CHOICE) {
            auto menu=CreatePopupMenu();
            if(!once)AppendMenuW(menu,MF_STRING|(choice.empty()?MF_CHECKED:0),1,L"自动检测");
            for(int i=0;i<int(editors.size());++i) {
                auto& editor=editors[i];
                bool current=once && choice.empty()?i==0:editor.program==fswin::path(wide(choice));
                AppendMenuW(menu,MF_STRING|(current?MF_CHECKED:0),i+10,menuText(editor.name).c_str());
            }
            if(GetMenuItemCount(menu)>0)AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            AppendMenuW(menu,MF_STRING,2,L"选择其他编辑器…");
            auto answer=popup(h,id,menu);
            if(answer==0)return false;
            if(answer!=2) {
                choice=answer==1?"":utfPath(editors.at(answer-10).program);
                return true;
            }
        }
        std::vector<wchar_t> filename(32768);
        OPENFILENAMEW file{sizeof(file)};
        file.hwndOwner=h;file.lpstrFile=filename.data();file.nMaxFile=DWORD(filename.size());
        file.lpstrTitle=L"选择外部编辑器";
        file.lpstrFilter=L"编辑器程序 (*.exe)\0*.exe\0";
        file.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
        if(!GetOpenFileNameW(&file))return false;
        if(!integrations::installed(filename.data())) {
            MessageBoxW(h,L"请选择本地已安装的 .exe 编辑器。",L"外部编辑器",MB_ICONWARNING);return false;
        }
        choice=toUtf8(filename.data());return true;
    }
    bool openDocument(HWND h,const fswin::path& target) {
        if(!target.is_absolute() || target.root_name().native().size()!=2 ||
           !integrations::defaultDocument(target))return false;
        wchar_t system[MAX_PATH]{};
        auto length=GetSystemDirectoryW(system,MAX_PATH);
        if(!length || length>=MAX_PATH)return false;
        SHELLEXECUTEINFOW spec{sizeof(spec)};
        spec.fMask=SEE_MASK_FLAG_NO_UI|SEE_MASK_NOASYNC;
        spec.hwnd=h;spec.lpVerb=L"open";spec.lpFile=target.c_str();
        spec.lpDirectory=system;spec.nShow=SW_SHOWNORMAL;
#ifdef MYGH_SCREEN_FIXTURE
        document=spec.lpFile;
        return true;
#else
        return ShellExecuteExW(&spec)!=FALSE;
#endif
    }
    void run(HWND h,const integrations::Launch& spec,bool shell=false,int status=STATUS) {
        if(spec.command.empty()){set(h,status,L"请检查本机工具和工作区路径。");return;}
#ifdef MYGH_SCREEN_FIXTURE
        captured=spec;
#else
        auto process=spec.start();
        if(!process){set(h,status,L"无法启动应用，请在「选项 → 集成」中检查程序路径。");return;}
        CloseHandle(process);
#endif
        set(h,status,shell?L"已打开终端":L"已交给外部编辑器打开");
    }
} externalTools;

struct OpenWith {
    fswin::path target;
    std::string choice=preferences.editor;
};
INT_PTR CALLBACK openWithProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<OpenWith*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<OpenWith*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);externalTools.scan();
        send(h,TOOL_LABEL,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{TOOL_PATH,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,TOOL_TARGET,form->target.wstring());
        externalTools.render(h,form->choice,true);
        return TRUE;
    }
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg!=WM_COMMAND || !form)return FALSE;
    int id=LOWORD(w);
    if(id==TOOL_CHOICE || id==TOOL_BROWSE) {
        externalTools.choose(h,id,form->choice,true);
        externalTools.render(h,form->choice,true);return TRUE;
    }
    if(id==IDOK && !externalTools.render(h,form->choice,true))return TRUE;
    if(id!=IDOK && id!=IDCANCEL)return FALSE;
    EndDialog(h,id);return TRUE;
}
template<class Check>
void openExternal(HWND h,const fswin::path& target,bool once,Check check,int status=STATUS) {
    OpenWith form{target};
    if(once || !externalTools.exists(externalTools.selectedEditor(form.choice).program)) {
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(TOOL_DIALOG),h,openWithProc,(LPARAM)&form)!=IDOK)return;
    }
    if(!check()){set(h,status,L"目标已不可用，请刷新工作区。");return;}
    auto editor=externalTools.selectedEditor(form.choice);
    externalTools.run(h,integrations::openEditor(editor.program,target),false,status);
}
void openWorkspaceTool(HWND h,int command,const std::string& path) {
    std::error_code error;
    auto root=fswin::absolute(wide(path),error).lexically_normal();
    auto available=[&]{return !error && fswin::is_directory(root,error);};
    if(!available()){set(h,STATUS,L"找不到工作区，请重新定位仓库。");return;}
    if(command==TOOL_SHELL)externalTools.run(h,integrations::openTerminal(root,preferences.commandPrompt),true);
    else openExternal(h,root,command==TOOL_ONCE,available);
}
