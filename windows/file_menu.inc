// Both file lists and the history list support keyboard context menus. Hit
// testing must reject empty space below the last item (LB_ITEMFROMPOINT snaps).
int listRowAt(HWND h,int id,LPARAM point) {
    auto hit=send(h,id,LB_ITEMFROMPOINT,0,point);
    int row=LOWORD(hit);
    RECT bounds{};
    if(HIWORD(hit) || send(h,id,LB_GETITEMRECT,row,(LPARAM)&bounds)==LB_ERR ||
       !PtInRect(&bounds,POINT{short(LOWORD(point)),short(HIWORD(point))}))return -1;
    return row;
}
int menuRowAt(HWND h,int id,LPARAM point,POINT& pt) {
    auto list=GetDlgItem(h,id);
    int current=int(send(h,id,LB_GETCURSEL));
    RECT bounds{};
    if(point==-1) {
        if(current<0 || send(h,id,LB_GETITEMRECT,current,(LPARAM)&bounds)==LB_ERR)return -1;
        pt={bounds.left+px(h,24),bounds.bottom};ClientToScreen(list,&pt);
        return current;
    }
    pt={short(LOWORD(point)),short(HIWORD(point))};
    auto local=pt;ScreenToClient(list,&local);
    return listRowAt(h,id,MAKELPARAM(local.x,local.y));
}
int contextRow(HWND h,int id,LPARAM point,POINT& pt) {
    int row=menuRowAt(h,id,point,pt);
    if(row<0)return -1;
    int current=int(send(h,id,LB_GETCURSEL));
    if(id==ITEMS && localLog && localView.commits.contains(row))return row;
    if(id==ITEMS && !localLog && !localView.stash && changeList.marked.contains(row))return row;
    if(current!=row) {
        send(h,id,LB_SETCURSEL,row);
        desktop.command(h,id,LBN_SELCHANGE);
    }
    return row;
}
bool fileList(int id) {
    return localMode && ((id==ITEMS && !localLog && !localView.stash) ||
                         (id==LOG_FILES && (localLog || localView.stash)));
}
#include "ignore_menu.inc"
struct FileTarget {
    std::filesystem::path relative,root;
    bool deleted=false;
    std::string web,oldPath;
    enum class View { Changes,History,Stash,Comparison } view=View::Changes;
    bool operator==(const FileTarget&) const=default;
    bool valid() const {return !relative.empty() && !root.empty();}
    bool available(bool regular=false) const {
        if(!valid() || deleted)return false;
        auto path=root;
        DWORD flags=GetFileAttributesW(root.c_str());
        if(flags==INVALID_FILE_ATTRIBUTES || (flags&FILE_ATTRIBUTE_REPARSE_POINT))return false;
        for(const auto& component:relative) {
            path/=component;
            flags=GetFileAttributesW(path.c_str());
            if(flags==INVALID_FILE_ATTRIBUTES || (flags&FILE_ATTRIBUTE_REPARSE_POINT))return false;
        }
        return !regular || !(flags&FILE_ATTRIBUTE_DIRECTORY);
    }
    bool canOpenDocument() const {
        return root.root_name().native().size()==2 && integrations::defaultDocument(relative) && available(true);
    }
    std::string gitPath() const {return toUtf8(relative.generic_wstring());}
    void diskActions(HMENU result) const {
        const auto option=MF_STRING|(available()?MF_ENABLED:MF_GRAYED);
        std::wstring current=view==View::Changes?L"":L"工作区文件 · ";
        AppendMenuW(result,option,FILE_REVEAL,(current+L"在资源管理器中显示").c_str());
        AppendMenuW(result,option,FILE_EDITOR,menuText(current+externalTools.editorCaption()).c_str());
        AppendMenuW(result,option,FILE_EDITOR_ONCE,(current+L"打开方式…").c_str());
        AppendMenuW(result,MF_STRING|(canOpenDocument()?MF_ENABLED:MF_GRAYED),FILE_DEFAULT_APP,
                    (current+L"用系统默认应用打开").c_str());
    }
    HMENU menu(IgnoreMenu* ignore=nullptr) const {
        auto result=CreatePopupMenu();
        if(ignore && view==View::Changes && !localView.merging() && !localView.detached && fileList(ITEMS)) {
            AppendMenuW(result,MF_STRING,DISCARD_SELECTED,L"丢弃变更…\tDel");
            AppendMenuW(result,MF_SEPARATOR,0,nullptr);
            ignore->paths={gitPath()};
            ignore->add(result);
        }
        AppendMenuW(result,MF_STRING,FILE_COPY_FULL,L"复制完整路径\tCtrl+Alt+C");
        AppendMenuW(result,MF_STRING,FILE_COPY_RELATIVE,L"复制相对路径\tCtrl+C");
        if(!oldPath.empty())AppendMenuW(result,MF_STRING,FILE_COPY_OLD,L"复制原相对路径");
        AppendMenuW(result,MF_SEPARATOR,0,nullptr);
        diskActions(result);
        if(view==View::Comparison) {
            AppendMenuW(result,MF_SEPARATOR,0,nullptr);
            auto flags=MF_STRING|(web.empty()?MF_GRAYED:MF_ENABLED);
            AppendMenuW(result,flags,LOG_WEB,L"在 GitHub 查看此版本");
            AppendMenuW(result,flags,LOG_COPY_WEB,L"复制此版本的链接");
            AppendMenuW(result,MF_SEPARATOR,0,nullptr);
            AppendMenuW(result,MF_STRING,PR_RESET_FILES,L"重置文件栏宽度");
        } else if(view==View::History) {
            AppendMenuW(result,MF_SEPARATOR,0,nullptr);
            historyLinkMenu(result,!web.empty(),true);
        }
        return result;
    }
    void perform(HWND h,int command) const {
        int status=view==View::Comparison?INFO:STATUS;
        if(!valid()){set(h,status,L"无法将该文件名转换为 Windows 路径");return;}
        if(view==View::Comparison && (command==LOG_WEB || command==LOG_COPY_WEB)) {
            if(web.empty()){set(h,status,L"无法确认此文件已在 origin 上");return;}
            if(command==LOG_WEB)browser(h,web);
            else set(h,status,Reader::copyUnicode(h,wide(web))?L"已复制文件版本链接":L"无法写入剪贴板");
            return;
        }
        if(command==LOG_WEB || command==LOG_COPY_WEB){useHistoryLink(h,command,web);return;}
        if(command==DISCARD_SELECTED && view==View::Changes){SendMessageW(h,WM_COMMAND,command,0);return;}
        if(command==FILE_COPY_OLD && !oldPath.empty()) {
            Reader copy;copy.original=oldPath;
            std::replace(copy.original.begin(),copy.original.end(),'/','\\');
            copy.copy(h,L"已复制原相对路径",status);return;
        }
        if(command==FILE_COPY_FULL || command==FILE_COPY_RELATIVE) {
            Reader copy;
            copy.original=utfPath(command==FILE_COPY_FULL?root/relative:relative);
            copy.copy(h,command==FILE_COPY_FULL?L"已复制完整路径":L"已复制相对路径",status);
        } else if(command==FILE_DEFAULT_APP) {
            if(!canOpenDocument()){set(h,status,L"当前工作区文件不可用或不支持用默认应用打开");return;}
            set(h,status,externalTools.openDocument(h,root/relative)?L"已交给系统默认应用打开":
                L"无法打开文件，请在 Windows 设置中检查默认应用");
        } else if(command==FILE_EDITOR || command==FILE_EDITOR_ONCE) {
            if(!available()){set(h,status,L"当前工作区中没有可打开的文件");return;}
            openExternal(h,root/relative,command==FILE_EDITOR_ONCE,[&]{return available();},status);
        } else if(command==FILE_REVEAL) {
            if(!available()){set(h,status,L"当前工作区中没有可定位的文件");return;}
            // Resolve a shell item, never execute a filename or command line.
            PIDLIST_ABSOLUTE item=nullptr;
            HRESULT result=SHParseDisplayName((root/relative).c_str(),nullptr,&item,0,nullptr);
            if(SUCCEEDED(result))result=SHOpenFolderAndSelectItems(item,0,nullptr,0);
            CoTaskMemFree(item);
            if(FAILED(result))set(h,status,L"无法在资源管理器中显示此文件");
        }
    }
};
FileTarget workspaceFile(const std::string& folder,const Json& entry,FileTarget::View view) {
    if(folder.empty())return {};
    auto name=entry.value(view==FileTarget::View::Changes?"path":"title","");
    if(name.empty() || name.find_first_of("\\:<>\"|?*")!=name.npos || name.find('\0')!=name.npos)return {};
    auto relative=std::filesystem::path(wide(name));
    if(relative.has_root_path() || utfPath(relative)!=name)return {};
    for(const auto& component:relative)
        if(!mygh::gitdetail::validWindowsName(utfPath(component),false))return {};
    std::error_code error;
    auto root=std::filesystem::absolute(wide(folder),error);
    if(error)return {};
    return {relative.make_preferred(),root.lexically_normal(),entry.value("kind","")=="删除",{},entry.value("oldPath",""),view};
}
FileTarget fileTarget(int id,int row,bool sourceRow=false) {
    if(id==ITEMS && !sourceRow)row=changeList.source(row);
    const auto& data=id==ITEMS?rows:localView.files;
    if(!fileList(id) || size_t(row)>=data.size())return {};
    auto target=workspaceFile(desktop.path,data.at(row),id==ITEMS?FileTarget::View::Changes:
        localView.stash?FileTarget::View::Stash:FileTarget::View::History);
    if(!target.valid())return {};
    if(id==LOG_FILES && localLog && !localView.stash && !localView.commits.multiple() &&
       size_t(desktop.cursor)<rows.size() && localView.summary.sha==rows.at(desktop.cursor).value("sha",""))
        target.web=mygh::historyUrl(desktop.origin.value("repo",""),rows.at(desktop.cursor),target.gitPath());
    return target;
}
// A listbox double-click below the last row can otherwise activate the
// previous selection. Resolve only a hit on the selected file's name area.
void editClickedFile(HWND h,int id,WPARAM keys,LPARAM point) {
    if(desktop.busy() || (keys&(MK_CONTROL|MK_SHIFT)) ||
       (id==ITEMS && (changeList.multiple() || short(LOWORD(point))<px(h,30))))return;
    int row=listRowAt(h,id,point);
    if(row<0 || row!=send(h,id,LB_GETCURSEL))return;
    auto target=fileTarget(id,row);
    if(!target.available(true)) {
        set(h,STATUS,L"当前工作区中没有可打开的文件");return;
    }
    target.perform(h,FILE_EDITOR);
}
// A staged/worktree pair has two rows but only one Windows path. Keep the
// displayed order when copying, including under a ranked path filter.
struct FileBatch {
    std::vector<FileTarget> targets;
    bool eligible=false,canCopy=true;
    bool operator==(const FileBatch&) const=default;
    static FileBatch current() {
        FileBatch result;
        std::set<std::filesystem::path> paths;
        for(int position:changeList.marked) {
            auto target=fileTarget(ITEMS,position);
            if(!target.valid())result.canCopy=false;
            else if(paths.insert(target.relative).second)result.targets.push_back(std::move(target));
            int source=changeList.source(position);
            if(size_t(source)<rows.size() && localView.selectable(rows.at(source)))result.eligible=true;
        }
        return result;
    }
    HMENU menu(IgnoreMenu* ignore=nullptr,const FileTarget* focus=nullptr) const {
        auto menu=CreatePopupMenu();
        if(ignore && !localView.detached && canCopy && fileList(ITEMS)) {
            auto label=L"丢弃选中 "+std::to_wstring(targets.size())+L" 个文件的变更…\tDel";
            AppendMenuW(menu,MF_STRING,DISCARD_SELECTED,label.c_str());
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            for(const auto& target:targets)ignore->paths.push_back(target.gitPath());
            ignore->add(menu);
        }
        UINT check=MF_STRING|(eligible?MF_ENABLED:MF_GRAYED);
        AppendMenuW(menu,check,FILE_INCLUDE,L"勾选选中项");
        AppendMenuW(menu,check,FILE_EXCLUDE,L"取消勾选选中项");
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        UINT copy=MF_STRING|(canCopy?MF_ENABLED:MF_GRAYED);
        AppendMenuW(menu,copy,FILE_COPY_FULL,L"复制选中项的完整路径\tCtrl+Alt+C");
        AppendMenuW(menu,copy,FILE_COPY_RELATIVE,L"复制选中项的相对路径\tCtrl+C");
        if(focus && focus->valid()) {
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            auto one=CreatePopupMenu();
            focus->diskActions(one);
            auto label=menuText(L"仅操作 "+focus->relative.filename().wstring());
            AppendMenuW(menu,MF_POPUP,UINT_PTR(one),label.c_str());
        }
        return menu;
    }
    void perform(HWND h,int command) const {
        if(!changeList.multiple() || desktop.busy() || !fileList(ITEMS))return;
        if(command==DISCARD_SELECTED){SendMessageW(h,WM_COMMAND,command,0);return;}
        if(command==FILE_INCLUDE || command==FILE_EXCLUDE) {
            if(eligible)desktop.chooseMarked(h,command);
            return;
        }
        if(command!=FILE_COPY_FULL && command!=FILE_COPY_RELATIVE)return;
        if(!canCopy || targets.empty()){set(h,STATUS,L"选中项含无效 Windows 路径，未复制");return;}
        Reader copy;
        for(auto& target:targets) {
            if(!copy.original.empty())copy.original+="\r\n";
            copy.original+=utfPath(command==FILE_COPY_FULL?target.root/target.relative:target.relative);
        }
        copy.copy(h,(L"已复制 "+std::to_wstring(targets.size())+L" 条路径").c_str());
    }
};
#include "discard_menu.inc"
void showFileMenu(HWND h,int id,LPARAM point) {
    if(!fileList(id) || desktop.busy())return;
    POINT pt{};
    int row=contextRow(h,id,point,pt);
    if(row<0) {
        if(id!=ITEMS || point==-1)return;
        auto menu=backgroundFileMenu();
        auto choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr);
        DestroyMenu(menu);
        if(choice && fileList(ITEMS) && !desktop.busy())SendMessageW(h,WM_COMMAND,choice,0);
        return;
    }
    IgnoreMenu ignore;
    if(id==ITEMS && changeList.multiple()) {
        auto group=FileBatch::current();
        auto marked=changeList.marked;
        auto focus=fileTarget(id,row);
        auto opened=generation;
        auto menu=group.menu(&ignore,&focus);
        auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr);
        DestroyMenu(menu);
        if(!command || opened!=generation || desktop.busy() || !fileList(id) || marked!=changeList.marked ||
           group!=FileBatch::current() || focus!=fileTarget(id,row) || ignore.perform(h,command))return;
        if(command==FILE_REVEAL || command==FILE_DEFAULT_APP || command==FILE_EDITOR || command==FILE_EDITOR_ONCE)
            focus.perform(h,command);
        else group.perform(h,command);
        return;
    }
    auto target=fileTarget(id,row);
    if(!target.valid()){set(h,STATUS,L"无法将该文件名转换为 Windows 路径");return;}
    auto opened=generation;
    auto menu=target.menu(&ignore);
    auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr);
    DestroyMenu(menu);
    if(command && opened==generation && !desktop.busy() && row==send(h,id,LB_GETCURSEL) && target==fileTarget(id,row) &&
       !ignore.perform(h,command))target.perform(h,command);
}

// Header actions never change list selection. The context menu intentionally
// omits working-tree mutations and uses the file list's existing path checks.
int headerCommand(HWND h,const DiffHeader& header,const FileTarget& target,bool menu,LPARAM location,bool full=false) {
    auto button=GetDlgItem(h,DIFF_COPY);
    if(!IsWindowVisible(button) || !IsWindowEnabled(button) || header.path.empty())return 0;
    if(!target.valid()) {
        set(h,GetDlgItem(h,PR_FILE_ACTIONS)?INFO:STATUS,L"无法将该文件名转换为 Windows 路径");return 0;
    }
    if(header.path!=wide(target.gitPath()) || header.previous!=wide(target.oldPath))return 0;
    if(!menu)return full?FILE_COPY_FULL:FILE_COPY_RELATIVE;
    POINT at{short(LOWORD(location)),short(HIWORD(location))};
    if(location==-1) {
        RECT r{};GetWindowRect(button,&r);
        at={r.left,r.bottom};
    }
    auto popup=target.menu();
    if(!popup)return 0;
    int command=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,at.x,at.y,0,h,nullptr);
    DestroyMenu(popup);
    return command;
}
void headerAction(HWND h,bool menu,LPARAM location,bool full=false) {
    int id=localLog || localView.stash?LOG_FILES:ITEMS;
    if(!fileList(id) || desktop.busy() || (id==ITEMS && changeList.multiple()))return;
    int row=int(send(h,id,LB_GETCURSEL));
    auto target=fileTarget(id,row);
    auto opened=generation;
    auto command=headerCommand(h,diffHeader,target,menu,location,full);
    if(command && opened==generation && !desktop.busy() && IsWindowVisible(GetDlgItem(h,DIFF_COPY)) &&
       row==send(h,id,LB_GETCURSEL) && target==fileTarget(id,row) && (id!=ITEMS || !changeList.multiple()))
        target.perform(h,command);
}
