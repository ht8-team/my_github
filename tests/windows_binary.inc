void binaryWindows(HWND h,bool night,const auto& settle) {
    const auto& data=imageReview.binary.data;
    auto require=[&](bool ok,int line) {
        if(!ok) {
            std::cerr<<"Binary preview failed at "<<line<<" data="<<data.dump()<<" rows="<<rows.dump()<<std::endl;
            std::exit(494);
        }
    };
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto choose=[&](std::string_view path,bool staged=false) {
        for(int i=0;i<int(changeList.indices.size());++i) {
            auto& file=rows.at(changeList.source(i));
            if(file.at("path").get_ref<const std::string&>()!=path || file.value("staged",false)!=staged)continue;
            send(h,ITEMS,LB_SETCURSEL,i);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),LPARAM(GetDlgItem(h,ITEMS)));
            require(settle(),__LINE__);return;
        }
        require(false,__LINE__);
    };
    auto card=[&] {
        return visible(BINARY_VIEW) && visible(BINARY_COPY) && !visible(PATCH_VIEW) && !visible(MODULE_VIEW) &&
            !visible(PIC_VIEW) && !visible(LOCAL_HUNK) && !visible(DIFF_OPTIONS) && !visible(DIFF_QUERY) && !patchView.total;
    };
    const std::string name="assets/音效.dat";
    desktop.open(h,night?"binary-dark":"binary-light");
    require(settle() && rows.size()==5,__LINE__);
    auto version=desktop.version;
    choose(name);
    require(card() && visible(BINARY_REVEAL) && visible(LOCAL_STAGE) && data.at("before")==8192 &&
        data.at("after")==12288 && snapshot(h,L"binary"),__LINE__);
    require(text(h,BINARY_VIEW).find(wide(name))!=std::wstring::npos &&
        text(h,BINARY_VIEW).find(pictureSize(12288))!=std::wstring::npos,__LINE__);
    auto target=fileTarget(ITEMS,int(send(h,ITEMS,LB_GETCURSEL)));
    require(target.available() && target.gitPath()==name,__LINE__);
    send(h,BINARY_COPY,BM_CLICK);
    require(OpenClipboard(h)!=FALSE,__LINE__);
    auto memory=GetClipboardData(CF_UNICODETEXT);
    auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
    require(value && wide(name)==value,__LINE__);
    GlobalUnlock(memory);EmptyClipboard();CloseClipboard();
    choose(name,true);
    require(card() && data.at("before")==4096 && data.at("after")==8192,__LINE__);
    choose("old.dat");
    require(card() && !visible(BINARY_REVEAL) && !data.contains("after") && data.at("before")==8,__LINE__);
    choose("new.dat");
    require(card() && visible(BINARY_REVEAL) && !data.contains("before") && data.at("after")==4,__LINE__);
    choose("notes.txt");
    require(!imageReview.ready() && !visible(BINARY_VIEW) && !visible(BINARY_COPY) && !visible(BINARY_REVEAL) &&
        visible(PATCH_VIEW) && visible(DIFF_OPTIONS) && patchView.preview.find("version 2")!=std::string::npos,__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    require(settle() && localLog && card() && data.at("before")==1024 && data.at("after")==4096 && !visible(BINARY_REVEAL),__LINE__);
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    require(snapshot(h,L"binary-history"),__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    send(h,LOCAL_CHANGES,BM_CLICK);
    require(settle() && !localView.stashes.empty(),__LINE__);
    send(h,STASH_VIEW,BM_CLICK);
    require(settle() && localView.stash && card() && data.at("before")==4096 && data.at("after")==6 &&
        !visible(BINARY_REVEAL) && snapshot(h,L"binary-stash"),__LINE__);
    send(h,STASH_VIEW,BM_CLICK);
    require(settle() && !localView.stash,__LINE__);
    for(bool sync:{false,true}) {
        PullPreview view(sync);
        if(!sync)view.base="review";
        auto popup=CreateDialogParamW(app,MAKEINTRESOURCEW(PR_PREVIEW_DIALOG),h,previewProc,LPARAM(&view));
        require(popup!=nullptr,__LINE__);
        ShowWindow(popup,SW_SHOWNA);
        for(int i=0;i<500 && view.task.valid();++i){Sleep(10);view.poll(popup);}
        require(!view.task.valid() && view.pictures.binary.ready() && view.pictures.binary.data.at("after")==4096 &&
            IsWindowVisible(GetDlgItem(popup,BINARY_VIEW)) && IsWindowVisible(GetDlgItem(popup,BINARY_COPY)) &&
            !IsWindowVisible(GetDlgItem(popup,PATCH_VIEW)) && !IsWindowVisible(GetDlgItem(popup,DIFF_OPTIONS)) &&
            snapshot(popup,sync?L"binary-sync":L"binary-pull"),__LINE__);
        auto binary=view.fileAt(0);
        require(binary.valid() && binary.web.empty() && !binary.canOpenDocument(),__LINE__);
        DestroyWindow(popup);
    }
    require(desktop.version==version && sizeChange(0,4)==L"增加 4 B" &&
        sizeChange(5ULL<<30,4ULL<<30).find(L"GiB")!=std::wstring::npos,__LINE__);
    std::cout<<"PASS binary preview, clipboard, layers, history, stash, PR and sync"<<std::endl;
}
