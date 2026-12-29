// Only the unfinished preview belongs here. Never persist a complete worker
// request, account, author, approval, or a precomputed set of commits to apply.
namespace rebaseDraft {
Json scope(const std::string& path,const Json& version) {
    auto absolute=std::filesystem::absolute(wide(path)).lexically_normal();
    return {{"owner",recentOwner()},{"root",toUtf8(absolute.wstring())},{"branch",version.at("branch")}};
}
std::filesystem::path folder(const Json& key) {
    auto name=key.dump();
    BYTE hash[32]{};
    DWORD length=sizeof(hash);
    if(!CryptHashCertificate2(L"SHA256",0,nullptr,reinterpret_cast<const BYTE*>(name.data()),
                              DWORD(name.size()),hash,&length) || length!=sizeof(hash))
        throw std::runtime_error("无法定位变基草稿");
    std::string suffix;
    for(auto b:hash) {
        constexpr auto digits="0123456789abcdef";
        suffix+=digits[b>>4];suffix+=digits[b&15];
    }
    return settingsFolder()/L"rebase-drafts"/suffix;
}
Json read(const Json& key) {
    auto dir=folder(key);
    std::vector<std::filesystem::path> failed;
    auto records=vault::load(dir,failed,dir/L"0.dpapi");
    if(!failed.empty())throw std::runtime_error("无法解密变基草稿");
    if(records.empty())return nullptr;
    auto& saved=records.front();
    if(saved.at("format")!=1 || saved.at("scope")!=key || saved.value("revision","").empty() ||
       saved.at("version").at("branch")!=key.at("branch") || !saved.at("answers").is_object() ||
       !saved.at("resolutions").is_object() || saved.value("target","").empty() ||
       saved.value("targetHead","").size()!=40 || saved.value("conflictSha","").size()!=40 ||
       saved.value("baseTree","").size()!=40 || saved.value("file","").empty())
        throw std::runtime_error("变基草稿不完整");
    return std::move(saved);
}
// Serialize cooperating windows. An older window must not replace or remove
// a newer draft, even when both previews point at identical Git revisions.
void update(const Json& key,const std::string& expected,Json data) {
    auto dir=folder(key);
    std::filesystem::create_directories(dir);
    auto lock=CreateFileW((dir/L"write.lock").c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
                         FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    if(lock==INVALID_HANDLE_VALUE)throw std::runtime_error("草稿正被使用");
    struct Guard {HANDLE handle;~Guard(){CloseHandle(handle);}} guard{lock};
    auto current=read(key);
    if((current.is_null()?!expected.empty():current.at("revision")!=expected))
        throw std::runtime_error("草稿已变化");
    if(data.is_null()) {
        if(expected.empty() || !std::filesystem::remove(dir/L"0.dpapi"))throw std::runtime_error("无法清除草稿");
        return;
    }
    GUID guid{};
    wchar_t identifier[40]{};
    if(FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid,identifier,40))throw std::runtime_error("无法标记草稿版本");
    data["id"]="0";data["format"]=1;data["scope"]=key;data["revision"]=toUtf8(identifier);
    if(data.dump().size()>1024*1024)throw std::length_error("草稿过大");
    vault::save(data,dir);
}
Json checkpoint(const Json& q,const Json& plan,const Json& file) {
    return {{"version",q.at("version")},{"target",q.at("target")},{"targetHead",q.at("targetHead")},
        {"remote",q.value("remote",false)},{"resolutions",q.value("resolutions",Json::object())},
        {"answers",q.at("answers")},{"file",file.at("path")},{"conflictSha",plan.at("conflictSha")},
        {"baseTree",plan.at("baseTree")},{"position",plan.at("position")},{"total",plan.at("total")}};
}
bool matches(const Json& draft,const Json& plan) {
    for(auto key:{"conflictSha","baseTree","targetHead","position","total"})
        if(!plan.contains(key) || plan.at(key)!=draft.at(key))return false;
    auto& files=plan.at("conflicts");
    auto& answers=draft.at("answers");
    if(files.size()<=answers.size() || files.at(answers.size()).at("path")!=draft.at("file"))return false;
    for(size_t i=0;i<answers.size();++i)
        if(!answers.contains(files.at(i).value("path","")))return false;
    return true;
}
}
