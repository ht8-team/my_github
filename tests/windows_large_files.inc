#include "lfs_fixture.hpp"
struct LargeDriver {
    int action,seen=0;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void require(bool ok,int line) {
        if(!ok) {
            std::cerr<<"Large file review failed at "<<line<<" rows="<<rows.dump()<<std::endl;
            std::exit(482);
        }
    }
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<LargeDriver*>(GetPropW(h,L"LargeDriver"));
        if(!self)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto dlg=GetWindow(h,GW_ENABLEDPOPUP);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        if(!self->seen) {
            require(send(dlg,LARGE_LIST,LB_GETCOUNT)==2 && text(dlg,HEADING).starts_with(L"1 个文件") &&
                    GetFocus()==GetDlgItem(dlg,IDCANCEL) && IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
            if(self->action==IDCANCEL)require(snapshot(dlg,L"large-files"),__LINE__);
            ++self->seen;send(dlg,self->action,BM_CLICK);
        } else if(GetDlgItem(dlg,AUTHOR_NAME)) {
            require(text(dlg,BODY_INPUT).find(L"MiB")!=std::wstring::npos && self->action==IDOK,__LINE__);
            ++self->seen;send(dlg,IDCANCEL,BM_CLICK);
        }
    }
};
struct LfsDriver {
    int action;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto state=reinterpret_cast<LfsDriver*>(GetPropW(owner,L"LfsDriver"));
        if(!state || state->seen)return;
        auto check=LargeDriver::require;
        check(GetTickCount64()<state->deadline,__LINE__);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg))return;
        state->seen=true;
        auto hash=text(dlg,LFS_HASH);
        check(text(dlg,LFS_PATH)==L"banner.png" && hash.size()==64 && GetFocus()==GetDlgItem(dlg,IDCANCEL),__LINE__);
        if(state->action==IDCANCEL) {
            check(snapshot(dlg,L"lfs-stage"),__LINE__);
            send(dlg,LFS_COPY,BM_CLICK);
            check(OpenClipboard(owner)!=FALSE,__LINE__);
            auto memory=GetClipboardData(CF_UNICODETEXT);
            auto data=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
            check(data && hash==data,__LINE__);
            GlobalUnlock(memory);EmptyClipboard();CloseClipboard();
        }
        send(dlg,state->action,BM_CLICK);
    }
};
struct CheckoutDriver {
    int action;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CheckoutDriver*>(GetPropW(h,L"CheckoutDriver"));
        if(!self || self->seen)return;
        auto check=LargeDriver::require;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto dlg=GetWindow(h,GW_ENABLEDPOPUP);
        if(!dlg || dlg==h || !IsWindowVisible(dlg))return;
        self->seen=true;
        check(GetFocus()==GetDlgItem(dlg,IDCANCEL) && send(dlg,LFS_FILES,LB_GETCOUNT)==3 &&
              !IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
        send(dlg,LFS_SELECT,BM_CLICK);
        check(send(dlg,LFS_FILES,LB_GETSELCOUNT)==1 && send(dlg,LFS_FILES,LB_GETSEL,0)==1,__LINE__);
        send(dlg,LFS_CLEAR,BM_CLICK);
        check(send(dlg,LFS_FILES,LB_GETSELCOUNT)==0 && !IsWindowEnabled(GetDlgItem(dlg,IDOK)),__LINE__);
        send(dlg,LFS_FILES,LB_SETSEL,TRUE,-1);
        SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(LFS_FILES,LBN_SELCHANGE),(LPARAM)GetDlgItem(dlg,LFS_FILES));
        check(send(dlg,LFS_FILES,LB_GETSELCOUNT)==2 && !send(dlg,LFS_FILES,LB_GETSEL,2) &&
            IsWindowEnabled(GetDlgItem(dlg,IDOK)) && text(dlg,LFS_SIZE).find(L"缺失")!=std::wstring::npos,__LINE__);
        if(self->action==IDCANCEL)check(snapshot(dlg,L"lfs-checkout"),__LINE__);
        send(dlg,self->action,BM_CLICK);
    }
};
struct LfsUploadDriver {
    int action;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto state=reinterpret_cast<LfsUploadDriver*>(GetPropW(owner,L"UploadDriver"));
        if(!state || state->seen)return;
        auto check=LargeDriver::require;
        check(GetTickCount64()<state->deadline,__LINE__);
        auto dlg=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dlg || dlg==owner || !IsWindowVisible(dlg) || !GetDlgItem(dlg,LFS_HASH))return;
        state->seen=true;
        check(GetFocus()==GetDlgItem(dlg,IDCANCEL) && send(dlg,LFS_FILES,LB_GETCOUNT)==2 &&
            text(dlg,LFS_HASH)==std::wstring(64,L'a') && text(dlg,LFS_PATH)==L"assets/banner.png" &&
            text(dlg,ROUTE_TITLE).find(L"SOCKS5")!=std::wstring::npos &&
            text(dlg,ROUTE_TITLE).find(L"@lin-demo")!=std::wstring::npos &&
            text(dlg,HEADING).find(displayDecimal(12)+L" MiB")!=std::wstring::npos,__LINE__);
        if(state->action==IDCANCEL)check(snapshot(dlg,L"lfs-upload"),__LINE__);
        send(dlg,LFS_FILES,LB_SETCURSEL,1);
        SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(LFS_FILES,LBN_SELCHANGE),(LPARAM)GetDlgItem(dlg,LFS_FILES));
        check(text(dlg,LFS_HASH)==std::wstring(64,L'b') && text(dlg,LFS_PATH)==L"archive/poster.png",__LINE__);
        send(dlg,LFS_COPY,BM_CLICK);
        check(text(dlg,LFS_COPY)==L"已复制",__LINE__);
        send(dlg,state->action,BM_CLICK);
    }
};
void uploadWindows(HWND h) {
    auto check=LargeDriver::require;
    for(int action:{IDCANCEL,IDOK}) {
        GitJob job;
        job.account={{"login","lin-demo"},{"mode","socks5"}};
        job.query={{"repo","octo-lab/desktop"}};
        Json files=Json::array();
        for(auto c:{'a','b'})files.push_back({{"path",c=='a'?"assets/banner.png":"archive/poster.png"},
            {"sha256",std::string(64,c)},{"commit",std::string(40,c=='a'?'1':'2')},{"bytes",(c=='a'?4:8)*1024*1024}});
        Json plan={{"files",files},{"bytes",12*1024*1024},{"created",false},{"tip",std::string(40,'3')},
                   {"ref",action==IDOK?"refs/tags/studio":"refs/heads/design"}};
        auto decision=std::async(std::launch::async,[&]{return job.confirmUpload(plan);});
        for(int i=0;i<500 && !job.reviewPending;++i)Sleep(10);
        LfsUploadDriver driver{action};
        check(SetPropW(h,L"UploadDriver",&driver) && SetTimer(h,192,45,LfsUploadDriver::tick),__LINE__);
        check(pollUpload(h,job) && driver.seen && decision.get()==(action==IDOK) && !job.reviewPending,__LINE__);
        KillTimer(h,192);RemovePropW(h,L"UploadDriver");
    }
    std::cout<<"PASS LFS upload review, worker approval, cancel, switch row and copy hash"<<std::endl;
}
void largeWindows(HWND h,bool night,const auto& settle) {
    uploadWindows(h);
    namespace fs=std::filesystem;
    auto require=LargeDriver::require;
    std::string folder=night?"large-dark":"large-light";
    fs::path root=folder;
    auto picture=root/"banner.png";
    auto save=[&](bool evening) {
        require(writeLandscape(picture,evening),__LINE__);
        std::ifstream input(picture,std::ios::binary);
        std::string png((std::istreambuf_iterator<char>(input)),{});
        input.close();
        CacheSample sample(root,png);
        std::ofstream(picture,std::ios::binary)<<sample.pointer;
    };
    save(false);
    desktop.open(h,folder);
    require(settle() && rows.size()==1 && imageReview.pair.after.cachedLfs &&
            IsWindowVisible(GetDlgItem(h,PIC_VIEW)),__LINE__);
    send(h,LOCAL_STAGE,BM_CLICK);
    require(settle() && desktop.staged==1,__LINE__);
    desktop.start(h,{{"op","commit"},{"version",desktop.version},{"message","记录海报指针"}});
    require(settle() && rows.empty(),__LINE__);
    save(true);
    SendMessageW(h,WM_COMMAND,RELOAD,0);
    require(settle() && imageReview.pair.paired() && imageReview.pair.before.cachedLfs &&
            imageReview.pair.after.cachedLfs && snapshot(h,L"lfs-cached"),__LINE__);
    require(writeLandscape(picture,true),__LINE__);
    std::ofstream(root/"notes.md")<<"keep";
    for(auto [name,mib]:{std::pair{"studio-video.mp4",128},std::pair{"source-assets.zip",64}}) {
        std::ofstream(root/name,std::ios::binary)<<"data";
        fs::resize_file(root/name,size_t(mib)*1024*1024);
    }
    SendMessageW(h,WM_COMMAND,RELOAD,0);
    require(settle() && rows.size()==4 && rows.front().value("lfsRaw",false) &&
            IsWindowEnabled(GetDlgItem(h,LOCAL_STAGE)) && text(h,LOCAL_STAGE)==L"暂存 LFS…" && !localView.chosen(rows.front()) &&
            localView.selection==3 && snapshot(h,L"lfs-original"),__LINE__);
    set(h,LOCAL_SUMMARY,L"更新设计说明");
    auto before=desktop.version;
    for(int action:{IDCANCEL,IDOK,LARGE_EXCLUDE}) {
        LargeDriver dialog{action};
        require(SetPropW(h,L"LargeDriver",&dialog) && SetTimer(h,186,45,LargeDriver::tick),__LINE__);
        send(h,LOCAL_COMMIT,BM_CLICK);
        KillTimer(h,186);RemovePropW(h,L"LargeDriver");
        require(dialog.seen==(action==IDOK?2:1) && settle() && desktop.version==before &&
                text(h,LOCAL_SUMMARY)==L"更新设计说明" && localView.selection==(action==LARGE_EXCLUDE?1:3),__LINE__);
    }
    for(auto& row:rows)require(localView.chosen(row)==(row.value("path","")=="notes.md"),__LINE__);
    for(int action:{IDCANCEL,IDOK}) {
        LfsDriver driver{action};
        require(SetPropW(h,L"LfsDriver",&driver) && SetTimer(h,187,45,LfsDriver::tick),__LINE__);
        send(h,LOCAL_STAGE,BM_CLICK);
        require(settle(),__LINE__);
        KillTimer(h,187);RemovePropW(h,L"LfsDriver");
        require(driver.seen && text(h,LOCAL_SUMMARY)==L"更新设计说明",__LINE__);
        if(action==IDCANCEL)require(desktop.version==before && !desktop.staged,__LINE__);
    }
    require(desktop.staged==1 && rows.size()==4 && rows.front().value("staged",false) &&
            !rows.front().value("partial",true) && imageReview.pair.after.cachedLfs && snapshot(h,L"lfs-staged"),__LINE__);
    auto entries=menuEntries(h,MENU_REPO);
    require(std::any_of(entries.begin(),entries.end(),[](const auto& e){return e.command==LFS_CHECKOUT && e.enabled;}),__LINE__);
    auto read=[](const fs::path& path) {
        std::ifstream input(path,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
    };
    auto png=read(picture);
    CacheSample current(root,png),deleted(root,"restored image"),unavailable(root,"not cached");
    std::ofstream(picture,std::ios::binary)<<current.pointer;
    auto stage=[&](const char* name,const CacheSample& sample) {
        std::ofstream(root/name,std::ios::binary)<<sample.pointer;
        auto version=mygh::local(folder,{{"op","changes"}}).at("version");
        require(mygh::local(folder,{{"op","stage"},{"path",name},{"version",version}}).at("ok").get<bool>(),__LINE__);
    };
    stage("cover.png",deleted);stage("poster.png",unavailable);
    fs::remove(root/"cover.png");fs::remove(unavailable.object);
    SendMessageW(h,WM_COMMAND,RELOAD,0);
    require(settle() && desktop.staged==3,__LINE__);
    auto originalIndex=desktop.version;
    for(int action:{IDCANCEL,IDOK}) {
        CheckoutDriver driver{action};
        require(SetPropW(h,L"CheckoutDriver",&driver) && SetTimer(h,188,45,CheckoutDriver::tick),__LINE__);
        menuCommand(h,LFS_CHECKOUT);
        require(settle(),__LINE__);
        KillTimer(h,188);RemovePropW(h,L"CheckoutDriver");
        require(driver.seen && desktop.version.at("head")==originalIndex.at("head") &&
            desktop.version.at("branch")==originalIndex.at("branch") && (action==IDOK || desktop.version==originalIndex) &&
            text(h,LOCAL_SUMMARY)==L"更新设计说明",__LINE__);
        if(action==IDCANCEL)require(read(picture)==current.pointer && !fs::exists(root/"cover.png"),__LINE__);
    }
    require(read(picture)==png && read(root/"cover.png")=="restored image" && read(root/"poster.png")==unavailable.pointer &&
            desktop.staged==3 && rows.size()==6 && snapshot(h,L"lfs-restored"),__LINE__);
    std::string switching=night?"lfs-switch-dark":"lfs-switch-light";
    desktop.open(h,switching);
    require(settle() && desktop.version.at("branch")=="main" && rows.empty() && preferences.autoLfs,__LINE__);
    auto switchTo=[&](const std::string& name){
        desktop.start(h,{{"op","checkout"},{"target",name},{"version",desktop.version},{"expectedTip",desktop.branchTips.at(name)},
                         {"followWorktree",true}});
        require(settle() && desktop.version.at("branch")==name && rows.empty(),__LINE__);
    };
    auto image=fs::path(switching)/"art.png";
    auto pending=fs::path(switching)/"uncached.png";
    auto pointer=[](const std::string& bytes){return bytes.starts_with("version https://git-lfs.github.com/spec/v1");};
    set(h,LOCAL_SUMMARY,L"保留主分支草稿");
    switchTo("evening");
    require(read(image)=="evening art" && pointer(read(pending)) && text(h,STATUS).find(L"待检出")!=std::wstring::npos &&
            snapshot(h,L"lfs-switch-missing"),__LINE__);
    struct DownloadDriver {
        static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
            auto dialog=GetWindow(owner,GW_ENABLEDPOPUP);
            if(!dialog || dialog==owner || !IsWindowVisible(dialog) || !GetDlgItem(dialog,LFS_FILES))return;
            KillTimer(owner,189);
            auto check=LargeDriver::require;
            check(send(dialog,LFS_FILES,LB_GETCOUNT)==1 && !IsWindowEnabled(GetDlgItem(dialog,LFS_SELECT)) &&
                  !IsWindowEnabled(GetDlgItem(dialog,IDOK)) && text(dialog,INFO).find(L"可下载 1")!=std::wstring::npos,__LINE__);
            send(dialog,LFS_FILES,LB_SETSEL,TRUE,0);
            SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(LFS_FILES,LBN_SELCHANGE),(LPARAM)GetDlgItem(dialog,LFS_FILES));
            check(text(dialog,IDOK)==L"下载并检出" && text(dialog,LFS_SIZE).find(L"下载 11 B")!=std::wstring::npos &&
                  text(dialog,LFS_HELP).find(L"octo-lab/desktop")!=std::wstring::npos &&
                  text(dialog,LFS_HELP).find(L"@lin-demo")!=std::wstring::npos && snapshot(dialog,L"lfs-download"),__LINE__);
            send(dialog,LFS_CLEAR,BM_CLICK);
            check(!IsWindowEnabled(GetDlgItem(dialog,IDOK)) && text(dialog,IDOK)==L"检出原件",__LINE__);
            send(dialog,IDCANCEL,BM_CLICK);
        }
    };
    require(SetTimer(h,189,40,DownloadDriver::tick)!=0,__LINE__);
    menuCommand(h,LFS_CHECKOUT);
    require(settle() && text(h,STATUS).find(L"已取消检出")!=std::wstring::npos && pointer(read(pending)),__LINE__);
    std::cout<<"PASS LFS download selection, account, size and cancel before transfer"<<std::endl;
    preferences.autoLfs=false;
    switchTo("main");
    require(pointer(read(image)) && !fs::exists(pending) && text(h,LOCAL_SUMMARY)==L"保留主分支草稿" &&
            text(h,STATUS).find(L"按设置保留")!=std::wstring::npos,__LINE__);
    preferences.autoLfs=true;
    switchTo("evening");switchTo("main");
    require(read(image)=="morning art" && !fs::exists(pending) && text(h,LOCAL_SUMMARY)==L"保留主分支草稿" &&
            text(h,STATUS).find(L"已从缓存检出")!=std::wstring::npos && snapshot(h,L"lfs-switch"),__LINE__);
    std::cout<<"PASS LFS branch switches, missing object notice, disabled automatic checkout and branch draft"<<std::endl;
    std::cout<<"PASS LFS checkout menu, multi-select, missing cache, cancel, restored bytes and preserved draft"<<std::endl;
    std::cout<<"PASS LFS native preview, copy, cancel, confirmed pointer and clean checkout"<<std::endl;
    std::cout<<"PASS large file dialog, explicit continue, exclusion, preserved draft and LFS cache"<<std::endl;
}
