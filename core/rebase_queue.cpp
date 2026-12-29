#include "rebase_queue.hpp"
#include <algorithm>

namespace mygh::gitdetail {
namespace {
std::string_view word(std::string_view& text) {
    auto first=text.find_first_not_of(" \t\r");
    if(first==text.npos){text={};return {};}
    text.remove_prefix(first);
    auto token=text.substr(0,text.find_first_of(" \t\r"));
    text.remove_prefix(token.size());
    return token;
}
struct Command {std::string_view name,alias;bool commit;};
constexpr Command commands[]={
    {"pick","p",true},{"edit","e",true},{"reword","r",true},{"fixup","f",true},
    {"squash","s",true},{"drop","d",true},{"revert","",true},{"merge","m",false},
    {"exec","x",false},{"break","b",false},{"label","l",false},{"reset","t",false},
    {"update-ref","u",false},{"noop","",false}
};
std::string displayText(const char* value) {
    if(!value)return {};
    std::string text(value);
    if(text.size()>1024) {
        size_t end=1024;
        while(end && (static_cast<unsigned char>(text[end])&0xc0)==0x80)--end;
        text.resize(end);text+="…";
    }
    for(char& c:text)if(static_cast<unsigned char>(c)<32)c=' ';
    try {(void)Json(text).dump();return text;}
    catch(const Json::exception&) {return "无法显示非 UTF-8 文本";}
}
}
void appendRebaseSteps(std::vector<RebaseInstruction>& out,std::string_view text,std::string_view comment) {
    while(!text.empty()) {
        auto end=text.find('\n');
        auto line=text.substr(0,end);
        text.remove_prefix(end==text.npos?text.size():end+1);
        auto begin=line.find_first_not_of(" \t\r");
        if(begin==line.npos || (!comment.empty() && line.substr(begin).starts_with(comment)))continue;
        if(out.size()>=100000)throw std::runtime_error("变基步骤过多，请在原工具中查看");
        auto op=word(line);
        RebaseInstruction step{"other",{}};
        for(auto& command:commands)if(op==command.name || op==command.alias) {
            step.action=command.name;
            if(command.commit || command.name=="merge") {
                auto token=word(line);
                if((command.name=="fixup" || command.name=="merge") && (token=="-C" || token=="-c"))
                    token=word(line);
                else if(command.name=="merge")token={}; // A label is not an object ID.
                if(token.size()>=4 && token.size()<=GIT_OID_HEXSZ &&
                   token.find_first_not_of("0123456789abcdefABCDEF")==token.npos)step.id=token;
            }
            break;
        }
        out.push_back(std::move(step));
    }
}
Json rebaseQueuePage(git_repository* repo,const std::vector<RebaseInstruction>& steps,size_t position,
                     const std::string& source,const Json& request) {
    constexpr size_t limit=50;
    if(source.size()!=GIT_OID_HEXSZ || !position || position>steps.size() || steps[position-1].action!="pick" ||
       steps[position-1].id.empty() || !source.starts_with(steps[position-1].id))
        throw std::runtime_error("当前步骤与重放队列不匹配，请刷新");
    size_t page=request.value("page",(position-1)/limit);
    if(page>(steps.size()-1)/limit)throw std::runtime_error("重放队列页码已变化，请刷新");
    Json rows=Json::array();
    for(size_t i=page*limit;i<std::min(steps.size(),(page+1)*limit);++i) {
        auto& step=steps[i];
        Json row={{"number",i+1},{"action",std::string(step.action)}};
        if(!step.id.empty()) {
            auto& key=i+1==position?source:step.id;
            git_oid id{};
            Commit commit;
            if(!git_oid_fromstrn(&id,key.data(),key.size()) &&
               !git_commit_lookup_prefix(commit.out(),repo,&id,key.size())) {
                row["sha"]=oid(git_commit_id(commit));
                row["title"]=displayText(git_commit_summary(commit));
                if(auto author=git_commit_author(commit))row["author"]=displayText(author->name);
            } else row["missing"]=true;
        }
        rows.push_back(std::move(row));
    }
    return {{"position",position},{"total",steps.size()},{"rows",std::move(rows)},
            {"page",page},{"pages",(steps.size()+limit-1)/limit},{"currentPage",(position-1)/limit}};
}
}
