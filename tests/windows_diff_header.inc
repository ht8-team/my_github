// Check the native control and real clipboard independently of the width or
// the active preview. The displayed label may contain an ellipsis or two paths.
void checkDiffHeader(HWND h,std::wstring path,ListTips& tips,bool keyboard=false) {
    auto require=[](bool ok,int line) {
        if(!ok){std::cerr<<"Diff header failed at "<<line<<std::endl;std::exit(453);}
    };
    auto button=GetDlgItem(h,DIFF_COPY);
    auto focus=GetFocus();
    auto status=GetDlgItem(h,PR_FILE_ACTIONS)?INFO:STATUS;
    auto previous=text(h,status);
    require(IsWindowVisible(button) && IsWindowEnabled(button) &&
            text(h,DIFF_COPY).find(path)!=std::wstring::npos,__LINE__);
    require(send(h,DIFF_COPY,WM_GETDLGCODE,VK_F1)&DLGC_WANTMESSAGE,__LINE__);
    send(h,DIFF_COPY,WM_KEYDOWN,VK_F1);
    require(tips.visible && tips.list==button && tips.content.find(path)!=std::wstring::npos,__LINE__);
    send(h,DIFF_COPY,WM_KEYDOWN,VK_ESCAPE);
    require(!tips.visible,__LINE__);
    if(keyboard) {
        require(send(h,DIFF_COPY,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE,__LINE__);
        send(h,DIFF_COPY,WM_KEYDOWN,VK_RETURN);
        auto seq=GetClipboardSequenceNumber();
        send(h,DIFF_COPY,WM_KEYDOWN,VK_RETURN,1L<<30);
        require(seq==GetClipboardSequenceNumber(),__LINE__);
    } else send(h,DIFF_COPY,BM_CLICK);
    std::replace(path.begin(),path.end(),L'/',L'\\');
    require(text(h,status)==L"已复制相对路径" && Reader::acquireClipboard(h),__LINE__);
    auto data=GetClipboardData(CF_UNICODETEXT);
    auto copied=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
    bool ok=copied && path==copied;
    if(copied)GlobalUnlock(data);
    CloseClipboard();
    require(ok,__LINE__);
    set(h,status,previous);
    if(focus && IsWindowVisible(focus) && IsWindowEnabled(focus))SetFocus(focus);
    std::cout<<"PASS native diff header path and tooltip"<<std::endl;
}
