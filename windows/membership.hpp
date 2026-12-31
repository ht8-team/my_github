#pragma once
#include "repositories.hpp"

namespace repositories {
// The target owns all mutations. A second library supplies paths only, and
// is read solely when the user explicitly chooses that profile.
struct Membership {
    struct Row {
        std::string path,alias,repo;
        bool present,chosen,active,pending;
        bool locked() const {return active || pending;}
        bool changed() const {return chosen!=present;}
    };
    Library before,source;
    std::vector<Row> rows;
    std::string owner,from,current;

    void load(const fs::path& folder,const std::string& id,const std::string& other,const std::string& active) {
        auto target=Library::read(folder,id);
        auto extra=other.empty()?Library{}:Library::read(folder,other);
        std::vector<Row> items;
        auto append=[&](const Library& list,bool present) {
            for(auto& path:list.paths) {
                if(!present && std::any_of(target.paths.begin(),target.paths.end(),
                    [&](const auto& p){return Library::sameLocation(p,path);}))continue;
                auto value=[&](const Names& map){return map.contains(path)?map.at(path):std::string{};};
                items.push_back({path,value(list.aliases),value(list.origins),present,present,
                    present && !active.empty() && Library::sameLocation(path,active),
                    present && list.pendingTagRecords.contains(path)});
            }
        };
        append(target,true);append(extra,false);
        before=std::move(target);source=std::move(extra);rows=std::move(items);
        owner=id;from=other;current=active;
    }
    Names additions() const {
        Names result;
        for(auto& row:rows)if(row.changed() && row.chosen)result.emplace(row.path,row.repo);
        return result;
    }
    Library save(const fs::path& folder,const Names& verified) const {
        if(verified!=additions())throw std::runtime_error("待添加的仓库已变化");
        return Library::update(folder,owner,[&](Library& target) {
            if(target!=before || (!verified.empty() && (from.empty() || Library::read(folder,from)!=source)))
                throw std::runtime_error("仓库列表已变化");
            for(auto& row:rows)if(row.changed()) {
                if(row.chosen) {
                    if(!source.contains(row.path))throw std::runtime_error("来源仓库已移除");
                    target.addUnopened(row.path,{{"repo",verified.at(row.path)}});
                } else {
                    if(row.locked() || !target.contains(row.path))throw std::runtime_error("仓库仍在使用");
                    target.forget(row.path);
                }
            }
        });
    }
};
}
