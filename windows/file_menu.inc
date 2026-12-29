// Both file lists and the history list support keyboard context menus. Hit
// testing must reject empty space below the last item (LB_ITEMFROMPOINT snaps).
int contextRow(HWND h,int id,LPARAM point,POINT& pt) {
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
    auto hit=send(h,id,LB_ITEMFROMPOINT,0,MAKELPARAM(local.x,local.y));
    int row=LOWORD(hit);
    if(HIWORD(hit) || send(h,id,LB_GETITEMRECT,row,(LPARAM)&bounds)==LB_ERR || !PtInRect(&bounds,local))return -1;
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
    bool operator==(const FileTarget&) const=default;
    bool valid() const {return !relative.empty() && !root.empty();}
    bool available() const {
        if(!valid() || deleted)return false;
        auto path=root;
        for(const auto& component:relative) {
            path/=component;
            DWORD flags=GetFileAttributesW(path.c_str());
            if(flags==INVALID_FILE_ATTRIBUTES || (flags&FILE_ATTRIBUTE_REPARSE_POINT))return false;
        }
        return true;
    }
    std::string gitPath() const {return toUtf8(relative.generic_wstring());}
    HMENU menu(IgnoreMenu* ignore=nullptr) const {
        auto result=CreatePopupMenu();
        if(ignore && !localView.merging() && !localView.detached && fileList(ITEMS)) {
            AppendMenuW(result,MF_STRING,DISCARD_SELECTED,L"丢弃变更…\tDel");
            AppendMenuW(result,MF_SEPARATOR,0,nullptr);
            ignore->paths={gitPath()};
            ignore->add(result);
        }
        AppendMenuW(result,MF_STRING,FILE_COPY_FULL,L"复制完整路径");
        AppendMenuW(result,MF_STRING,FILE_COPY_RELATIVE,L"复制相对路径\tCtrl+C");
        if(!oldPath.empty())AppendMenuW(result,MF_STRING,FILE_COPY_OLD,L"复制原相对路径");
        AppendMenuW(result,MF_SEPARATOR,0,nullptr);
        const auto option=MF_STRING|(available()?MF_ENABLED:MF_GRAYED);
        const auto current=localLog || localView.stash?L"工作区文件 · ":L"";
        AppendMenuW(result,option,FILE_REVEAL,L"在资源管理器中显示");
        AppendMenuW(result,option,FILE_EDITOR,menuText(current+externalTools.editorCaption()).c_str());
        AppendMenuW(result,option,FILE_EDITOR_ONCE,(std::wstring(current)+L"打开方式…").c_str());
        if(localLog && !localView.stash) {
            AppendMenuW(result,MF_SEPARATOR,0,nullptr);
            historyLinkMenu(result,!web.empty(),true);
        }
        return result;
    }
    void perform(HWND h,int command) const {
        if(!valid()){set(h,STATUS,L"无法将该文件名转换为 Windows 路径");return;}
        if(command==LOG_WEB || command==LOG_COPY_WEB){useHistoryLink(h,command,web);return;}
        if(command==DISCARD_SELECTED){SendMessageW(h,WM_COMMAND,command,0);return;}
        if(command==FILE_COPY_OLD && !oldPath.empty()) {
            Reader copy;copy.original=oldPath;
            std::replace(copy.original.begin(),copy.original.end(),'/','\\');
            copy.copy(h,L"已复制原相对路径");return;
        }
        if(command==FILE_COPY_FULL || command==FILE_COPY_RELATIVE) {
            Reader copy;
            copy.original=utfPath(command==FILE_COPY_FULL?root/relative:relative);
            copy.copy(h,command==FILE_COPY_FULL?L"已复制完整路径":L"已复制相对路径");
        } else if(command==FILE_EDITOR || command==FILE_EDITOR_ONCE) {
            if(!available()){set(h,STATUS,L"当前工作区中没有可打开的文件");return;}
            openExternal(h,root/relative,command==FILE_EDITOR_ONCE,[&]{return available();});
        } else if(command==FILE_REVEAL) {
            if(!available()){set(h,STATUS,L"当前工作区中没有可定位的文件");return;}
            // Resolve a shell item, never execute a filename or command line.
            PIDLIST_ABSOLUTE item=nullptr;
            HRESULT result=SHParseDisplayName((root/relative).c_str(),nullptr,&item,0,nullptr);
            if(SUCCEEDED(result))result=SHOpenFolderAndSelectItems(item,0,nullptr,0);
            CoTaskMemFree(item);
            if(FAILED(result))set(h,STATUS,L"无法在资源管理器中显示此文件");
        }
    }
};
FileTarget fileTarget(int id,int row,bool sourceRow=false) {
    if(id==ITEMS && !sourceRow)row=changeList.source(row);
    const auto& data=id==ITEMS?rows:localView.files;
    if(!fileList(id) || size_t(row)>=data.size() || desktop.path.empty())return {};
    const auto& entry=data.at(row);
    auto name=entry.value(id==ITEMS?"path":"title","");
    if(name.empty() || name.find_first_of("\\:<>\"|?*")!=name.npos || name.find('\0')!=name.npos)return {};
    auto relative=std::filesystem::path(wide(name));
    if(relative.has_root_path() || utfPath(relative)!=name)return {};
    for(const auto& component:relative) {
        const auto& part=component.native();
        if(part.empty() || part.back()==L'.' || part.back()==L' ')return {};
    }
    std::error_code error;
    auto root=std::filesystem::absolute(wide(desktop.path),error);
    if(error)return {};
    FileTarget target{relative.make_preferred(),root.lexically_normal(),entry.value("kind","")=="删除",{},entry.value("oldPath","")};
    if(id==LOG_FILES && localLog && !localView.stash && !localView.commits.multiple() &&
       size_t(desktop.cursor)<rows.size() && localView.summary.sha==rows.at(desktop.cursor).value("sha",""))
        target.web=mygh::historyUrl(desktop.origin.value("repo",""),rows.at(desktop.cursor),name);
    return target;
}
// A listbox double-click below the last row can otherwise activate the
// previous selection. Resolve only a hit on the selected file's name area.
void editClickedFile(HWND h,int id,WPARAM keys,LPARAM point) {
    if(desktop.busy() || (keys&(MK_CONTROL|MK_SHIFT)) ||
       (id==ITEMS && (changeList.multiple() || short(LOWORD(point))<px(h,30))))return;
    auto hit=send(h,id,LB_ITEMFROMPOINT,0,point);
    int row=LOWORD(hit);
    RECT r{};
    if(HIWORD(hit) || row!=send(h,id,LB_GETCURSEL) || send(h,id,LB_GETITEMRECT,row,(LPARAM)&r)==LB_ERR ||
       !PtInRect(&r,POINT{short(LOWORD(point)),short(HIWORD(point))}))return;
    auto target=fileTarget(id,row);
    if(!target.available() || (GetFileAttributesW((target.root/target.relative).c_str())&FILE_ATTRIBUTE_DIRECTORY)) {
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
    HMENU menu(IgnoreMenu* ignore=nullptr) const {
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
        AppendMenuW(menu,copy,FILE_COPY_FULL,L"复制选中项的完整路径");
        AppendMenuW(menu,copy,FILE_COPY_RELATIVE,L"复制选中项的相对路径\tCtrl+C");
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
        auto menu=group.menu(&ignore);
        auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr);
        DestroyMenu(menu);
        if(command && fileList(id) && marked==changeList.marked && group==FileBatch::current() &&
           !ignore.perform(h,command))group.perform(h,command);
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
