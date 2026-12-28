// Check native menus and the actual Unicode clipboard on the synthetic repo.
// Do not launch Explorer on the unattended runner.
bool fileMenuChecks(HWND h,int id,const std::filesystem::path& file,bool deleted) {
    POINT pt{};
    auto row=contextRow(h,id,-1,pt);
    if(row<0)return false;
    auto target=fileTarget(id,row);
    auto full=std::filesystem::absolute(file).lexically_normal();
    if(!target.valid() || target.root/target.relative!=full || target.deleted!=deleted ||
       target.available()==deleted || fileTarget(id,-1).valid())return false;
    auto menu=target.menu();
    bool valid=GetMenuState(menu,FILE_COPY_RELATIVE,MF_BYCOMMAND)==MF_ENABLED &&
        GetMenuState(menu,FILE_COPY_FULL,MF_BYCOMMAND)==MF_ENABLED &&
        bool(GetMenuState(menu,FILE_EDITOR,MF_BYCOMMAND)&MF_GRAYED)==deleted &&
        bool(GetMenuState(menu,FILE_EDITOR_ONCE,MF_BYCOMMAND)&MF_GRAYED)==deleted &&
        bool(GetMenuState(menu,FILE_REVEAL,MF_BYCOMMAND)&MF_GRAYED)==deleted;
    DestroyMenu(menu);
    if(!valid)return false;
    auto checkCopy=[&](int command,const std::wstring& expected) {
        target.perform(h,command);
        if(!OpenClipboard(h))return false;
        auto memory=GetClipboardData(CF_UNICODETEXT);
        auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
        bool ok=value && expected==value;
        if(value)GlobalUnlock(memory);
        CloseClipboard();
        return ok;
    };
    return checkCopy(FILE_COPY_RELATIVE,L"assets\\lake.png") && checkCopy(FILE_COPY_FULL,full.native());
}
