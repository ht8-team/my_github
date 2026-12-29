// All picker instances share one read slot. Only the UI thread accesses it.
// The worker owns just the path. Closing a popup retires its ticket without
// blocking on a large checkout or handing its result to another profile.
struct RepositoryReader {
    std::future<Json> task;
    uint64_t serial=0;
    static Json read(const std::wstring& folder) {
        try {
            auto path=std::filesystem::absolute(folder);
            auto root=path.root_path();
            if(root.native().size()!=3 || root.native()[1]!=L':' || GetDriveTypeW(root.c_str())!=DRIVE_FIXED)
                return {{"skipped",true}};
            return mygh::local(utfPath(path),{{"op","repositorySummary"}});
        } catch(...) {return {{"ok",false}};}
    }
} repositoryReader;

struct RepositoryStatus {
    std::vector<Json> values;
    std::string owner;
    uint64_t ticket=0;
    int pending=-1;
    static constexpr UINT timer=5;
    mutable bool ticking=false;
    void wake(HWND h) const {
        if(!ticking)ticking=SetTimer(h,timer,45,nullptr)!=0;
    }
    void stop(HWND h) {
        KillTimer(h,timer);ticking=false;
    }
    void refresh(HWND h) {
        pending=-1;
        std::fill(values.begin(),values.end(),Json(nullptr));
        InvalidateRect(GetDlgItem(h,PICKER_LIST),nullptr,FALSE);
        wake(h);
    }
    // Resolve the next visible row at dispatch time. Filtering, scrolling
    // and duplicate MRU entries do not change the original library index.
    int next(HWND h) const {
        auto list=GetDlgItem(h,PICKER_LIST);
        if(!IsWindowVisible(list))return -1;
        RECT bounds{};GetClientRect(list,&bounds);
        int top=int(send(h,PICKER_LIST,LB_GETTOPINDEX)),first=-1;
        int selectedRow=int(send(h,PICKER_LIST,LB_GETCURSEL));
        int count=int(send(h,PICKER_LIST,LB_GETCOUNT));
        for(int row=top;row>=0 && row<count;++row) {
            RECT area{};
            if(send(h,PICKER_LIST,LB_GETITEMRECT,row,(LPARAM)&area)==LB_ERR || area.top>=bounds.bottom)break;
            auto index=send(h,PICKER_LIST,LB_GETITEMDATA,row);
            if(area.bottom<=0 || size_t(index)>=values.size() || !values[index].is_null())continue;
            if(row==selectedRow)return int(index);
            if(first<0)first=int(index);
        }
        return first;
    }
    int poll(HWND h,const std::vector<std::wstring>& entries) {
        auto& reader=repositoryReader;
        if(owner!=recentOwner()){stop(h);return -1;}
        int updated=-1;
        if(reader.task.valid()) {
            if(reader.task.wait_for(0s)!=std::future_status::ready)return -1;
            Json result;
            try {result=reader.task.get();} catch(...) {result={{"ok",false}};}
            if(ticket==reader.serial && size_t(pending)<values.size()) {
                updated=pending;
                values[updated]=std::move(result);
            }
            pending=-1;
        }
        int index=next(h);
        if(index<0)stop(h);
        else {
            pending=index;ticket=++reader.serial;
            try {reader.task=std::async(std::launch::async,RepositoryReader::read,entries[index]);}
            catch(...) {values[index]={{"ok",false}};pending=-1;updated=index;}
        }
        if(updated>=0)InvalidateRect(GetDlgItem(h,PICKER_LIST),nullptr,FALSE);
        return updated;
    }
    static std::wstring describe(const Json& value) {
        if(value.is_null())return L"正在读取本地状态…";
        if(value.value("skipped",false))return L"只自动检查本机固定磁盘上的仓库";
        if(!value.value("ok",false))return L"无法读取本地仓库，按 F5 重试";
        auto line=wide(value.value("branch",""));
        if(value.value("unborn",false))line+=L"    ·    尚无提交";
        auto n=value.value("changed",size_t{});
        line+=n?L"    ·    "+displayCount(n)+L" 个文件有改动":L"    ·    工作区干净";
        if(value.value("conflicts",false))line+=L"    ·    有冲突";
        if(value.contains("upstream")) {
            line+=value.value("inferred",false)?L"\r\n对比  ":L"\r\n跟踪  ";
            line+=wide(value.value("upstream",""))+L"    ·    领先 "+displayCount(value.value("ahead",size_t{}))+
                L"    落后 "+displayCount(value.value("behind",size_t{}));
        }
        return line;
    }
};
