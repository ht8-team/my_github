std::filesystem::path placesFolder(){return vault::root().parent_path()/L"places";}
std::map<std::string,Json> places;
void loadPlaces() {
    std::vector<std::filesystem::path> failed;
    for(auto& entry:vault::load(placesFolder(),failed)) {
        if(!entry.contains("pins") || !entry.contains("recent"))continue;
        auto id=entry.at("id").get<std::string>();
        places[id]=std::move(entry);
    }
}
bool pinned(const Json& profile,const std::string& repo) {
    auto found=places.find(profile.at("id").get<std::string>());
    if(found==places.end())return false;
    for(const auto& name:found->second.at("pins"))
        if(!_stricmp(repo.c_str(),name.get_ref<const std::string&>().c_str()))return true;
    return false;
}
bool savePlace(HWND h,const Json& profile,const std::string& repo,bool toggle) {
    try {
        auto id=profile.at("id").get<std::string>();
        auto entry=places.contains(id)?places.at(id):Json{{"id",id},{"pins",Json::array()},{"recent",Json::array()}};
        auto& list=entry.at(toggle?"pins":"recent");
        auto names=list.get<std::vector<std::string>>();
        bool existed=std::erase_if(names,[&](const auto& s){return !_stricmp(repo.c_str(),s.c_str());})!=0;
        if(!toggle || !existed)names.insert(names.begin(),repo);
        if(!toggle && names.size()>8)names.resize(8);
        list=names;
        vault::save(entry,placesFolder());
        places[id]=std::move(entry);
        return true;
    } catch(...) {set(h,STATUS,L"无法保存本机仓库记录");return false;}
}
Json dashboard(const Json& profile) {
    auto cards=Json::array();
    auto add=[&](std::string title,std::string note,Json next) {
        cards.push_back({{"title",title},{"detail",note},{"next",next}});
    };
    auto id=profile.at("id").get<std::string>();
    auto repositories=[&](const char* key,const char* note) {
        if(places.contains(id))for(const auto& name:places.at(id).at(key))
            add(name.get<std::string>(),note,{{"op","repo"},{"repo",name}});
    };
    add("我的仓库","文件、提交与工作流",{{"op","repos"}});
    repositories("pins","本机置顶");
    add("Issues","我参与的问题",{{"op","issues"}});
    add("Pull requests","待处理的变更",{{"op","pulls"}});
    add("已加星仓库","GitHub 收藏",{{"op","stars"}});
    repositories("recent","最近访问");
    return {{"ok",true},{"rows",cards}};
}

struct Transfer {
    std::string id;
    std::future<Json> task;
    std::atomic_bool cancel{false};
} transfer;
void saveAsset(HWND h,Json asset) {
    if(transfer.task.valid()){set(h,STATUS,L"已有附件正在下载，请稍后再试");return;}
    auto name=wide(asset.value("name",""));
    for(auto& c:name)if(c<32 || wcschr(L"\\/:*?\"<>|",c))c=L'_';
    name.erase(0,name.find_first_not_of(L" ."));
    wchar_t file[MAX_PATH]{};
    wcsncpy_s(file,name.empty()?L"release.bin":name.c_str(),_TRUNCATE);
    OPENFILENAMEW dialog{sizeof dialog};
    dialog.hwndOwner=h;dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;
    dialog.lpstrTitle=L"保存附件到新文件";
    dialog.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
    if(!GetSaveFileNameW(&dialog))return;
    auto profile=accounts.at(selected);
    transfer.id=profile.value("id","");
    transfer.cancel=false;
    transfer.task=std::async(std::launch::async,[profile,asset,path=std::wstring(file)]()->Json {
        auto error=[](const char* message)->Json{return {{"ok",false},{"error",message}};};
        if(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES)return error("文件已存在，请选择新文件名");
        auto temp=path+L".mygh.part";
        int fd=-1;
        if(_wsopen_s(&fd,temp.c_str(),_O_CREAT|_O_EXCL|_O_BINARY|_O_WRONLY,_SH_DENYRW,_S_IREAD|_S_IWRITE))
            return error("无法创建临时文件，请更换保存位置");
        auto file=_fdopen(fd,"wb");
        if(!file){_close(fd);DeleteFileW(temp.c_str());return error("无法打开临时文件");}
        auto reply=mygh::download(profile,asset,file,{},&transfer.cancel);
        bool closed=fclose(file)==0;
        if(!reply.value("ok",false) || !closed || !MoveFileW(temp.c_str(),path.c_str())) {
            DeleteFileW(temp.c_str());
            if(reply.value("ok",false))return error("无法保存附件，请检查空间及文件名");
        }
        return reply;
    });
    set(h,STATUS,L"正在下载并校验附件…");
}
