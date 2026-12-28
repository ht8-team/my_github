#pragma once
#include "vault.hpp"
#include <map>
#include <set>

namespace repositories {
using mygh::Json;
namespace fs=std::filesystem;
using Names=std::map<std::string,std::string>;

// A repository belongs to the account's library until it is explicitly
// removed. Recency is a separate, bounded projection of that library.
struct Library {
    std::vector<std::string> paths,recent;
    Names owners,aliases,origins;
    bool operator==(const Library&) const=default;
    bool contains(const std::string& path) const {
        return std::find(paths.begin(),paths.end(),path)!=paths.end();
    }
    void remember(const std::string& path,const Json& origin) {
        if(!contains(path))paths.push_back(path);
        std::erase(recent,path);recent.insert(recent.begin(),path);
        if(recent.size()>10)recent.resize(10);
        origins.erase(path);owners.erase(path);
        auto repo=origin.value("repo","");
        if(!repo.empty() && mygh::githubRepository(repo)==repo) {
            origins[path]=repo;
            owners[path]=repo.substr(0,repo.find('/'));
        }
    }
    void forget(const std::string& path) {
        std::erase(recent,path);std::erase(paths,path);
        owners.erase(path);aliases.erase(path);origins.erase(path);
    }
    void relocate(const std::string& old,const std::string& path,const Json& origin) {
        if(old!=path) {
            if(!contains(old) || contains(path))throw std::runtime_error("目标记录已变化");
            if(aliases.contains(old))aliases[path]=aliases.at(old);
            forget(old);
        }
        remember(path,origin);
    }
    static Json identity(const std::string& id) {
        Json key={{"id",id}};
        if(id.starts_with("ssh-"))key["sshRepo"]="";
        return key;
    }
    Json encode(const std::string& id) const {
        auto data=identity(id);
        data.update({{"version",1},{"paths",paths},{"recent",recent},{"owners",owners},
                     {"aliases",aliases},{"origins",origins}});
        return data;
    }
    static Library read(const fs::path& folder,const std::string& id) {
        auto file=vault::file(identity(id),folder);
        std::vector<fs::path> failed;
        auto records=vault::load(folder,failed,file);
        if(!failed.empty())throw std::runtime_error("无法读取仓库列表");
        if(records.empty())return {};
        auto& data=records.front();
        Library list;
        list.paths=data.at("paths").get<std::vector<std::string>>();
        list.owners=data.value("owners",Names{});
        // v0.23 and earlier stored the last ten paths in MRU order.
        if(!data.contains("version"))list.recent=list.paths;
        else {
            if(data.at("version")!=1)throw std::runtime_error("未知的仓库列表版本");
            list.recent=data.at("recent").get<std::vector<std::string>>();
            list.origins=data.at("origins").get<Names>();
            list.aliases=data.at("aliases").get<Names>();
        }
        std::set<std::string> known;
        for(const auto& path:list.paths)
            if(path.empty() || path.find('\0')!=path.npos || !known.insert(path).second)
                throw std::runtime_error("仓库路径无效");
        std::set<std::string> seen;
        for(const auto& path:list.recent)
            if(!known.contains(path) || !seen.insert(path).second || seen.size()>10)
                throw std::runtime_error("最近仓库列表无效");
        for(const auto* map:{&list.owners,&list.aliases,&list.origins})
            for(auto& [path,value]:*map)
                if(!known.contains(path) || value.empty() || value.find_first_of("\r\n")!=value.npos ||
                   value.find('\0')!=value.npos)throw std::runtime_error("仓库记录无效");
        for(auto& [path,repo]:list.origins)
            if(mygh::githubRepository(repo)!=repo)throw std::runtime_error("仓库来源无效");
        return list;
    }
    // Every mutation starts from the latest encrypted record while holding a
    // per-profile lock. A second window cannot silently roll back a removal.
    template<class Change>
    static Library update(const fs::path& folder,const std::string& id,Change change) {
        fs::create_directories(folder);
        auto file=vault::file(identity(id),folder);
        file+=L".lock";
        auto lock=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
            FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
        if(lock==INVALID_HANDLE_VALUE)throw std::runtime_error("仓库列表正被其他窗口使用");
        struct Close {HANDLE file;~Close(){CloseHandle(file);}} close{lock};
        Library result=read(folder,id);
        change(result);
        vault::save(result.encode(id),folder);
        return result;
    }
};
}
