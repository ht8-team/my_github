repositories::Library repoLibrary;
auto recentFolder(){return vault::root().parent_path()/L"local-repositories";}
std::string recentOwner(){return selected<0?"0":accounts.at(selected).value("id","0");}
void loadRecent() {
    repoLibrary={};
#ifndef MYGH_SCREEN_FIXTURE
    try {repoLibrary=repositories::Library::read(recentFolder(),recentOwner());}
    catch(const std::exception&) {} // Edits re-read the record and fail closed.
#endif
}
template<class Change>
bool editLibrary(HWND h,Change change) {
    try {
#ifndef MYGH_SCREEN_FIXTURE
        repoLibrary=repositories::Library::update(recentFolder(),recentOwner(),change);
#else
        auto copy=repoLibrary;change(copy);repoLibrary=std::move(copy);
#endif
        return true;
    } catch(const std::exception&) {
        set(h,STATUS,L"无法更新仓库列表。请检查本机记录或重新打开应用，原记录已保留。");
        return false;
    }
}
std::wstring folderName(const std::string& path) {
    auto value=wide(path);
    return value.substr(value.find_last_of(L"\\/")+1);
}
std::wstring repositoryTitle(const std::string& path) {
    auto found=repoLibrary.aliases.find(path);
    return found==repoLibrary.aliases.end()?folderName(path):wide(found->second);
}
