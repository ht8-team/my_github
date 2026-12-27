#include "github.hpp"
#include <charconv>
#include <string_view>
#include <stdexcept>

namespace mygh {
namespace {
struct Range {
    int line=0,remaining=0;
    bool parse(std::string_view& src) {
        auto integer=[&](int& value) {
            auto [end,ec]=std::from_chars(src.data(),src.data()+src.size(),value);
            if(ec!=std::errc{} || value<0 || value>1000000000)return false;
            src.remove_prefix(end-src.data());
            return true;
        };
        if(!integer(line))return false;
        remaining=1;
        if(src.starts_with(',')){src.remove_prefix(1);if(!integer(remaining))return false;}
        return !remaining || line>0;
    }
};
}

// GitHub expects a blob line number and LEFT/RIGHT side, never a patch offset.
Json reviewLines(const Json& q,const Json& files) {
    const auto path=q.at("path").get<std::string>();
    const auto sha=q.at("sha").get<std::string>();
    const int chunk=q.value("chunk",0);
    if(chunk<0 || chunk>100000)throw std::runtime_error("差异页码无效");
    const int skip=chunk*60;
    Json rows=Json::array();
    for(const auto& file:files) {
        if(file.at("filename")!=path || !file.contains("patch") || !file.at("patch").is_string())continue;
        std::string_view patch=file.at("patch").get_ref<const std::string&>();
        Range old,newer;
        bool inHunk=false;
        int index=0;
        while(!patch.empty()) {
            auto end=patch.find('\n');
            auto line=patch.substr(0,end);
            patch.remove_prefix(end==patch.npos?patch.size():end+1);
            if(line.starts_with("@@ -")) {
                auto header=line.substr(4);
                inHunk=old.parse(header) && header.starts_with(" +");
                if(inHunk) {
                    header.remove_prefix(2);
                    inHunk=newer.parse(header) && header.starts_with(" @@");
                }
                continue;
            }
            if(!inHunk || line.starts_with("\\ No newline"))continue;
            bool left=line.starts_with('-'),added=line.starts_with('+');
            if((!left && !added && !line.starts_with(' ')) || (!added && !old.remaining) ||
               (!left && !newer.remaining)){inHunk=false;continue;}
            int number=left?old.line:newer.line;
            if(!added){++old.line;--old.remaining;}
            if(!left){++newer.line;--newer.remaining;}
            if(index++<skip)continue;
            if(rows.size()>=60) {
                auto next=q;
                next.erase("scroll");next.erase("cursor");next.erase("first");
                next["chunk"]=chunk+1;
                rows.push_back({{"title","继续查看差异 →"},{"detail",path},{"next",next}});
                break;
            }
            auto label=(left?"旧行 ":added?"新增 ":"行 ")+std::to_string(number);
            auto target=q.at("repo").get<std::string>()+" #"+q.at("number").get<std::string>()+
                " · "+sha.substr(0,10)+"\n"+path+" · "+label;
            Json next={{"op","mutate"},{"action","inline"},{"label","发表行内评论"},{"input","评论内容"},
                {"repo",q.at("repo")},{"number",q.at("number")},{"sha",sha},{"path",path},
                {"side",left?"LEFT":"RIGHT"},{"line",number},{"target",target},{"context",std::string(line)}};
            rows.push_back({{"title",label+"   "+std::string(line)},{"detail",path},{"next",next}});
        }
        break;
    }
    if(rows.empty())throw std::runtime_error("没有可评论的差异行，请返回并刷新变更");
    return {{"rows",rows}};
}
}
