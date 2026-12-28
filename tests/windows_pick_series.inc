struct SeriesDriver {
    int step=0;
    bool cancel=false;
    ULONGLONG deadline=GetTickCount64()+15000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto driver=reinterpret_cast<SeriesDriver*>(GetPropW(owner,L"SeriesDriver"));
        if(!driver)return;
        if(GetTickCount64()>driver->deadline)std::exit(319);
        auto dialog=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!dialog || dialog==owner || !IsWindowVisible(dialog))return;
        if(driver->step==0 && GetDlgItem(dialog,PICKER_LIST)) {
            if(send(dialog,PICKER_LIST,LB_GETCOUNT)!=1 || !text(dialog,HEADING).starts_with(L"拣选 2 个提交") ||
               text(dialog,IDOK).find(L"stable")==std::wstring::npos)std::exit(320);
            send(dialog,PICK_SWITCH,BM_CLICK);
            if(!snapshot(dialog,L"series-target"))std::exit(321);
            ++driver->step;send(dialog,IDOK,BM_CLICK);
        } else if(driver->step==1 && GetDlgItem(dialog,CONFLICT_EDITOR)) {
            if(!text(dialog,ROUTE_TITLE).starts_with(L"拣选 2 / 2") || text(dialog,HEADING)!=L"file.txt" ||
               !snapshot(dialog,L"series-conflict"))std::exit(322);
            send(dialog,CONFLICT_EDITOR,EM_SETSEL,0,-1);
            send(dialog,CONFLICT_EDITOR,EM_REPLACESEL,TRUE,(LPARAM)L"combined\r");
            ++driver->step;send(dialog,IDOK,BM_CLICK);
        } else if(driver->step==2 && GetDlgItem(dialog,SERIES_LIST)) {
            if(send(dialog,SERIES_LIST,LB_GETCOUNT)!=2 || text(dialog,HEADING).find(L"stable")==std::wstring::npos ||
               !text(dialog,INFO).starts_with(L"保留当前") || text(dialog,IDOK)!=L"拣选 2 个提交")std::exit(323);
            auto line=[&](int index) {
                auto n=send(dialog,SERIES_LIST,LB_GETTEXTLEN,index);
                if(n<0 || n>2048)std::exit(324);
                std::wstring result(size_t(n)+1,0);
                send(dialog,SERIES_LIST,LB_GETTEXT,index,(LPARAM)result.data());
                return result;
            };
            if(!line(0).starts_with(L"增加历史记录") || !line(1).starts_with(L"调整历史记录布局") ||
               line(1).find(L"已解决 1 个冲突")==std::wstring::npos ||
               !snapshot(dialog,L"series-confirm"))std::exit(325);
            set(dialog,AUTHOR_EMAIL,L"invalid");send(dialog,IDOK,BM_CLICK);
            if(!IsWindow(dialog) || !text(dialog,INFO).starts_with(L"请核对"))std::exit(326);
            set(dialog,AUTHOR_EMAIL,L"review@example.invalid");
            set(dialog,AUTHOR_NAME,L"Review Fixture");
            ++driver->step;send(dialog,driver->cancel?IDCANCEL:IDOK,BM_CLICK);
        }
    }
};
bool seriesWindows(HWND h,bool night,const auto& settle) {
    auto fail=[](int line){std::cerr<<"Series check failed at "<<line<<std::endl;return false;};
    std::string folder=night?"series-dark":"series-light";
    desktop.open(h,folder);
    if(!settle() || !rows.empty() || localLog)return fail(__LINE__);
    auto original=desktop.version,prior=desktop.branchTips;
    send(h,LOCAL_HISTORY,BM_CLICK);
    if(!settle() || rows.size()!=4 || !historyClick(h,2,MK_CONTROL) || !settle() ||
       localView.commits.contiguous() || !snapshot(h,L"series-selection"))return fail(__LINE__);
    auto menu=commitMenu(2);
    bool available=GetMenuState(menu,LOG_PICK,MF_BYCOMMAND)==MF_ENABLED;
    DestroyMenu(menu);
    if(!available)return fail(__LINE__);
    for(bool cancel:{true,false}) {
        SeriesDriver driver{0,cancel};
        if(!SetPropW(h,L"SeriesDriver",&driver) || !SetTimer(h,92,40,SeriesDriver::tick))return fail(__LINE__);
        SendMessageW(h,WM_COMMAND,LOG_PICK,0);
        bool done=settle();
        KillTimer(h,92);RemovePropW(h,L"SeriesDriver");
        auto state=mygh::local(folder,{{"op","changes"}});
        if(!done || driver.step!=3 || state.at("version")!=original || !state.at("rows").empty() ||
           state.at("branchTips").at("main")!=prior.at("main") ||
           (state.at("branchTips").at("stable")==prior.at("stable"))!=cancel)return fail(__LINE__);
        if(cancel && (!localLog || localView.commits.rows!=std::set<int>{0,2}))return fail(__LINE__);
    }
    return !localLog && text(h,STATUS).find(L"共 2 个提交")!=std::wstring::npos;
}
