#pragma once
#include "vault.hpp"
#include "fork.hpp"
#include <map>
#include <set>

namespace repositories {
using mygh::Json;
namespace fs=std::filesystem;
using Names=std::map<std::string,std::string>;

// A repository belongs to the account's library until it is explicitly
// removed. Recency is a separate, bounded projection of that library.
struct Library {
    std::vector<std::string> paths,recent,locations,pinned;
    Names owners,aliases,origins;
    using Checkouts=std::map<std::string,Json>;
    Checkouts parents,fetchCheckouts,pushCheckouts,pendingTagRecords;
    // One profile per encrypted library. Neither a reused path nor a new
    // origin should inherit a different checkout's publication reminders.
    Json pendingTags(const std::string& path,const std::string& repo,const Json& checkout) const {
        auto it=pendingTagRecords.find(path);
        if(it==pendingTagRecords.end() || !checkout.is_object() || it->second.at("checkout")!=checkout ||
           !origins.contains(path) || origins.at(path)!=repo)return Json::object();
        return it->second.at("targets");
    }
    void rememberTag(const std::string& path,const std::string& repo,const Json& checkout,const Json& tag) {
        if(!origins.contains(path) || origins.at(path)!=repo || !checkout.is_object() ||
           checkout.value("path","")!=path || !checkout.contains("directory") || !checkout.contains("admin"))
            throw std::runtime_error("请重新打开仓库并核对远程地址");
        auto targets=pendingTags(path,repo,checkout);
        targets[tag.at("name").get<std::string>()]=tag.at("target");
        pendingTagRecords[path]={{"checkout",checkout},{"targets",std::move(targets)}};
    }
    void forgetTags(const std::string& path,const std::string& repo,const Json& checkout,const Json& expected) {
        auto targets=pendingTags(path,repo,checkout);
        if(targets.empty())return;
        // Apply only observations made about the same direct tag objects.
        for(const auto& [name,target]:expected.items())
            if(targets.contains(name) && targets.at(name)==target)targets.erase(name);
        if(targets.empty())pendingTagRecords.erase(path);
        else pendingTagRecords.at(path)["targets"]=std::move(targets);
    }
    bool matches(const Checkouts& records,const std::string& path,const std::string& repo,const Json& checkout) const {
        auto it=records.find(path);
        return it!=records.end() && checkout.is_object() && it->second==checkout &&
            origins.contains(path) && origins.at(path)==repo;
    }
    bool pushAfterCommit(const std::string& path,const std::string& repo,const Json& checkout) const {
        return matches(pushCheckouts,path,repo,checkout);
    }
    bool automatic(const std::string& path,const std::string& repo,const Json& checkout) const {
        return matches(fetchCheckouts,path,repo,checkout);
    }
    void setAutomatic(const std::string& path,const std::string& repo,const Json& checkout,bool enable) {
        setCheckoutOption(fetchCheckouts,path,repo,checkout,enable);
    }
    void setPushAfterCommit(const std::string& path,const std::string& repo,const Json& checkout,bool enable) {
        setCheckoutOption(pushCheckouts,path,repo,checkout,enable);
    }
private:
    void setCheckoutOption(Checkouts& records,const std::string& path,const std::string& repo,const Json& checkout,bool enable) {
        if(!origins.contains(path) || origins.at(path)!=repo || !checkout.is_object() ||
           checkout.value("path","")!=path || !checkout.contains("directory") || !checkout.contains("admin"))
            throw std::runtime_error("请重新打开仓库并核对远程地址");
        if(enable)records[path]=checkout;
        else if(matches(records,path,repo,checkout))records.erase(path);
        else throw std::runtime_error("工作树设置已变化");
    }
public:
    std::vector<Json> removedTrees;
    void prepareRemoval(const std::string& path,const Json& receipt) {
        for(const auto& entry:removedTrees)if(entry.at("receipt").at("id")==receipt.at("id"))
            throw std::runtime_error("恢复记录已存在");
        Json entry={{"receipt",receipt},{"path",path},{"known",contains(path)}};
        auto position=std::find(pinned.begin(),pinned.end(),path);
        if(position!=pinned.end())entry["pinIndex"]=size_t(position-pinned.begin());
        if(aliases.contains(path))entry["alias"]=aliases.at(path);
        if(origins.contains(path))entry["origin"]=origins.at(path);
        if(parents.contains(path))entry["parent"]=parents.at(path);
        removedTrees.insert(removedTrees.begin(),std::move(entry));
    }
    void finishRemoval(const Json& receipt,bool restore,bool cancel=false) {
        auto found=std::find_if(removedTrees.begin(),removedTrees.end(),[&](const Json& entry){return entry.at("receipt")==receipt;});
        if(found==removedTrees.end())throw std::runtime_error("恢复记录已变化");
        auto path=found->value("path","");
        if(!cancel && !restore){forget(path);return;}
        if(restore && found->value("known",false) && !contains(path)) {
            paths.push_back(path);
            if(found->contains("pinIndex"))
                pinned.insert(pinned.begin()+std::min(found->at("pinIndex").get<size_t>(),pinned.size()),path);
            if(found->contains("alias"))aliases[path]=found->at("alias").get<std::string>();
            if(found->contains("origin")) {
                auto name=found->value("origin","");
                origins[path]=name;owners[path]=name.substr(0,name.find('/'));
                if(found->contains("parent"))parents[path]=found->at("parent");
            }
        }
        removedTrees.erase(found);
    }
    Json parent(const std::string& path,const std::string& origin) const {
        auto found=parents.find(path);
        if(found==parents.end() || !origins.contains(path) || origins.at(path)!=origin)return nullptr;
        return found->second;
    }
    std::string target(const std::string& path,const std::string& origin) const {
        auto value=parent(path,origin);
        return value.is_null()?origin:value.value("repo","");
    }
    void setParent(const std::string& path,const std::string& origin,const Json& before,const Json& after) {
        if(!contains(path) || !origins.contains(path) || origins.at(path)!=origin || parent(path,origin)!=before)
            throw std::runtime_error("仓库列表已变化，请重新打开仓库");
        if(after.is_null())parents.erase(path);
        else {mygh::checkParent(origin,after);parents[path]=after;}
    }
    bool operator==(const Library&) const=default;
    bool contains(const std::string& path) const {
        return std::find(paths.begin(),paths.end(),path)!=paths.end();
    }
    bool isPinned(const std::string& path) const {
        return std::find(pinned.begin(),pinned.end(),path)!=pinned.end();
    }
    void setPinned(const std::string& path,bool value) {
        if(!contains(path))throw std::runtime_error("仓库记录已变化");
        if(value) {
            if(!isPinned(path))pinned.insert(pinned.begin(),path);
        } else std::erase(pinned,path);
    }
    void movePin(const std::string& path,int delta) {
        auto it=std::find(pinned.begin(),pinned.end(),path);
        if(it==pinned.end() || (delta!=-1 && delta!=1))throw std::runtime_error("请重新选择置顶仓库");
        if(delta<0?it!=pinned.begin():it+1!=pinned.end())std::iter_swap(it,it+delta);
    }
    bool lastOpened(const std::string& path) const {
        return !recent.empty() && recent.front()==path && contains(path);
    }
    static std::string originName(const Json& origin) {
        if(!origin.is_object() || (origin.contains("repo") && !origin.at("repo").is_string()))
            throw std::runtime_error("仓库来源无效");
        auto repo=origin.value("repo","");
        if(!repo.empty() && mygh::githubRepository(repo)!=repo)throw std::runtime_error("仓库来源无效");
        return repo;
    }
    static bool validLocation(const std::string& path) {
        return path.size()>=3 && ((path[0]>='A' && path[0]<='Z') || (path[0]>='a' && path[0]<='z')) &&
            path[1]==':' && path[2]=='\\' && path.find_first_of("<>:\"/|?*",2)==path.npos &&
            std::none_of(path.begin(),path.end(),[](unsigned char c){return c<32;}) &&
            fs::u8path(path).lexically_normal().native()==fs::u8path(path).native();
    }
    static bool sameLocation(const std::string& a,const std::string& b) {
        return CompareStringOrdinal(fs::u8path(a).c_str(),-1,fs::u8path(b).c_str(),-1,TRUE)==CSTR_EQUAL;
    }
    void rememberLocation(const std::string& checkout) {
        auto parent=fs::u8path(checkout).parent_path().lexically_normal().u8string();
        std::string location(parent.begin(),parent.end());
        if(!validLocation(location))return;
        std::erase_if(locations,[&](const auto& prior){return sameLocation(prior,location);});
        locations.insert(locations.begin(),location);
        if(locations.size()>5)locations.resize(5);
    }
    // Batch registration must not change recency or replace the settings of
    // a checkout registered by another window since the preview.
    void addUnopened(const std::string& path,const Json& origin) {
        if(path.empty() || std::any_of(paths.begin(),paths.end(),[&](const auto& p){return sameLocation(p,path);}))
            throw std::runtime_error("仓库列表已变化，请重新拖入");
        auto repo=originName(origin);
        paths.push_back(path);
        updateOrigin(path,repo);
    }
    void remember(const std::string& path,const Json& origin,bool created=false) {
        auto repo=originName(origin);
        if(created)rememberLocation(path);
        if(!contains(path))paths.push_back(path);
        std::erase(recent,path);recent.insert(recent.begin(),path);
        if(recent.size()>10)recent.resize(10);
        updateOrigin(path,repo);
    }
    void updateOrigin(const std::string& path,const std::string& repo) {
        if(!contains(path) || (!repo.empty() && mygh::githubRepository(repo)!=repo))
            throw std::runtime_error("请先核对仓库记录和远程地址");
        if(!origins.contains(path) || origins.at(path)!=repo) {
            parents.erase(path);fetchCheckouts.erase(path);pushCheckouts.erase(path);pendingTagRecords.erase(path);
        }
        origins.erase(path);owners.erase(path);
        if(!repo.empty()) {
            origins[path]=repo;
            owners[path]=repo.substr(0,repo.find('/'));
        }
    }
    void forget(const std::string& path) {
        std::erase(pinned,path);std::erase(recent,path);std::erase(paths,path);
        owners.erase(path);aliases.erase(path);origins.erase(path);parents.erase(path);fetchCheckouts.erase(path);pushCheckouts.erase(path);pendingTagRecords.erase(path);
    }
    void renameCheckout(const std::string& old,const std::string& target) {
        if(contains(target))throw std::runtime_error("目标路径已登记");
        if(!contains(old))return;
        for(auto* entries:{&paths,&recent,&pinned})std::replace(entries->begin(),entries->end(),old,target);
        auto rekey=[&](auto& records) {
            auto entry=records.extract(old);
            if(entry.empty())return;
            entry.key()=target;records.insert(std::move(entry));
        };
        rekey(owners);rekey(aliases);rekey(origins);rekey(parents);fetchCheckouts.erase(old);pushCheckouts.erase(old);pendingTagRecords.erase(old);
    }
    void relocate(const std::string& old,const std::string& path,const Json& origin) {
        if(old!=path && (!contains(old) || contains(path)))throw std::runtime_error("目标记录已变化");
        auto retained=parent(old,originName(origin));
        if(old!=path) {
            std::replace(pinned.begin(),pinned.end(),old,path);
            if(aliases.contains(old))aliases[path]=aliases.at(old);
            forget(old);
        }
        remember(path,origin);
        if(!retained.is_null())parents[path]=retained;
    }
    bool canReclone(const std::string& old,const std::string& target,const std::string& repo) const {
        if(target.empty() || !contains(old) || !origins.contains(old) || origins.at(old)!=repo)return false;
        auto normalized=fs::u8path(target).lexically_normal().make_preferred().wstring();
        for(const auto& path:paths) {
            if(path==old)continue;
            auto entry=fs::u8path(path).lexically_normal().make_preferred().wstring();
            if(CompareStringOrdinal(entry.c_str(),-1,normalized.c_str(),-1,TRUE)==CSTR_EQUAL)return false;
        }
        return true;
    }
    void reclone(const std::string& old,const std::string& target,const std::string& repo,const Json& origin) {
        if(!canReclone(old,target,repo) || originName(origin)!=repo)throw std::runtime_error("仓库记录已变化");
        relocate(old,target,origin);
        // Reusing the same directory name does not restore its old checkout identity.
        fetchCheckouts.erase(target);pushCheckouts.erase(target);pendingTagRecords.erase(target);
        rememberLocation(target);
    }
    static Json identity(const std::string& id) {
        Json key={{"id",id}};
        if(id.starts_with("ssh-"))key["sshRepo"]="";
        return key;
    }
    Json encode(const std::string& id) const {
        auto data=identity(id);
        data.update({{"version",1},{"paths",paths},{"recent",recent},{"pinned",pinned},{"locations",locations},{"owners",owners},
                     {"aliases",aliases},{"origins",origins},{"parents",parents},{"fetchCheckouts",fetchCheckouts},
                     {"pushCheckouts",pushCheckouts},{"pendingTags",pendingTagRecords},{"removedTrees",removedTrees}});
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
            list.pinned=data.value("pinned",std::vector<std::string>{});
            for(const auto& location:data.value("locations",std::vector<std::string>{})) {
                if(!validLocation(location) || list.locations.size()>=5 ||
                   std::any_of(list.locations.begin(),list.locations.end(),[&](const auto& prior){return sameLocation(prior,location);}))
                    throw std::runtime_error("最近仓库位置无效");
                list.locations.push_back(location);
            }
            list.origins=data.at("origins").get<Names>();
            list.aliases=data.at("aliases").get<Names>();
            list.parents=data.value("parents",decltype(list.parents){});
            list.fetchCheckouts=data.value("fetchCheckouts",decltype(list.fetchCheckouts){});
            list.pushCheckouts=data.value("pushCheckouts",Checkouts{});
            list.pendingTagRecords=data.value("pendingTags",Checkouts{});
            list.removedTrees=data.value("removedTrees",std::vector<Json>{});
            for(const auto& entry:list.removedTrees) {
                auto& receipt=entry.at("receipt");
                if(entry.value("path","").empty() || receipt.value("id","").empty() ||
                   (entry.contains("pinIndex") && !entry.at("pinIndex").is_number_unsigned()) ||
                   receipt.at("tree").value("common","").empty() || receipt.at("tree").value("path","").empty() ||
                   !receipt.at("state").is_object())throw std::runtime_error("工作树恢复记录无效");
            }
        }
        std::set<std::string> known;
        for(const auto& path:list.paths)
            if(path.empty() || path.find('\0')!=path.npos || !known.insert(path).second)
                throw std::runtime_error("仓库路径无效");
        std::set<std::string> seen;
        for(const auto& path:list.recent)
            if(!known.contains(path) || !seen.insert(path).second || seen.size()>10)
                throw std::runtime_error("最近仓库列表无效");
        seen.clear();
        for(const auto& path:list.pinned)
            if(!known.contains(path) || !seen.insert(path).second)
                throw std::runtime_error("置顶仓库列表无效");
        for(const auto* map:{&list.owners,&list.aliases,&list.origins})
            for(auto& [path,value]:*map)
                if(!known.contains(path) || value.empty() || value.find_first_of("\r\n")!=value.npos ||
                   value.find('\0')!=value.npos)throw std::runtime_error("仓库记录无效");
        for(auto& [path,repo]:list.origins)
            if(mygh::githubRepository(repo)!=repo)throw std::runtime_error("仓库来源无效");
        for(auto& [path,parent]:list.parents)mygh::checkParent(list.origins.at(path),parent);
        for(const auto* records:{&list.fetchCheckouts,&list.pushCheckouts})for(const auto& [path,checkout]:*records)
            if(!list.origins.contains(path) || !checkout.is_object() || checkout.value("path","")!=path ||
               !checkout.contains("directory") || !checkout.contains("admin"))
                throw std::runtime_error("仓库选项的工作树记录无效");
        for(const auto& [path,record]:list.pendingTagRecords) {
            auto& checkout=record.at("checkout");
            auto& tags=record.at("targets");
            if(!list.origins.contains(path) || checkout.value("path","")!=path ||
               !checkout.contains("directory") || !checkout.contains("admin") || !tags.is_object())
                throw std::runtime_error("待发布标签的工作树记录无效");
            for(const auto& [name,value]:tags.items()) {
                auto& id=value.get_ref<const std::string&>();
                if(name.empty() || id.size()!=40 || id.find_first_not_of("0123456789abcdef")!=id.npos)
                    throw std::runtime_error("待发布标签记录无效");
            }
        }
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
