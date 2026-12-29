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
void largeWindows(HWND h,bool night,const auto& settle) {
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
    std::cout<<"PASS LFS native preview, copy, cancel, confirmed pointer and clean checkout"<<std::endl;
    std::cout<<"PASS large file dialog, explicit continue, exclusion, preserved draft and LFS cache"<<std::endl;
}
