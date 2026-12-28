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
struct FileTarget {
    std::filesystem::path relative,root;
    bool deleted=false;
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
    HMENU menu() const {
        auto result=CreatePopupMenu();
        const auto option=MF_STRING|(available()?MF_ENABLED:MF_GRAYED);
        const auto current=localLog || localView.stash?L"工作区文件 · ":L"";
        AppendMenuW(result,option,FILE_EDITOR,menuText(current+externalTools.editorCaption()).c_str());
        AppendMenuW(result,option,FILE_EDITOR_ONCE,(std::wstring(current)+L"打开方式…").c_str());
        AppendMenuW(result,option,FILE_REVEAL,L"在资源管理器中显示");
        AppendMenuW(result,MF_SEPARATOR,0,nullptr);
        AppendMenuW(result,MF_STRING,FILE_COPY_FULL,L"复制完整路径");
        AppendMenuW(result,MF_STRING,FILE_COPY_RELATIVE,L"复制相对路径\tCtrl+C");
        return result;
    }
    void perform(HWND h,int command) const {
        if(!valid()){set(h,STATUS,L"无法将该文件名转换为 Windows 路径");return;}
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
FileTarget fileTarget(int id,int row) {
    if(id==ITEMS)row=changeList.source(row);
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
    return {relative.make_preferred(),root.lexically_normal(),entry.value("kind","")=="删除"};
}
void showFileMenu(HWND h,int id,LPARAM point) {
    if(!fileList(id) || desktop.busy())return;
    POINT pt{};
    int row=contextRow(h,id,point,pt);
    if(row<0)return;
    auto target=fileTarget(id,row);
    if(!target.valid()){set(h,STATUS,L"无法将该文件名转换为 Windows 路径");return;}
    auto menu=target.menu();
    auto command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr);
    DestroyMenu(menu);
    if(command && row==send(h,id,LB_GETCURSEL) && target==fileTarget(id,row))target.perform(h,command);
}
