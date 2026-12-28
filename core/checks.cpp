#include "github.hpp"
#include <set>
#include <stdexcept>

namespace mygh {
// The query shape is fixed by the client. Only generated indices become
// aliases; the owner, name and immutable commit IDs are all GraphQL variables.
Json checkQuery(const Json& q) {
    auto repo=q.at("repo").get<std::string>();
    endpoint({{"op","repo"},{"repo",repo}});
    auto slash=repo.find('/');
    const auto& list=q.at("shas");
    if(!list.is_array() || list.empty() || list.size()>30)throw std::runtime_error("检查列表大小无效");
    Json variables={{"owner",repo.substr(0,slash)},{"name",repo.substr(slash+1)}};
    std::string args="$owner:String!,$name:String!",fields;
    std::set<std::string> seen;
    for(size_t i=0;i<list.size();++i) {
        auto id=list.at(i).get<std::string>();
        if(id.size()!=40 || id.find_first_not_of("0123456789abcdef")!=id.npos || !seen.insert(id).second)
            throw std::runtime_error("检查列表提交 ID 无效或重复");
        auto key="c"+std::to_string(i);
        variables[key]=id;
        args+=",$"+key+":GitObjectID!";
        fields+=key+":object(oid:$"+key+"){...CommitChecks} ";
    }
    return {{"query","query ReviewChecks("+args+"){repository(owner:$owner,name:$name){"+fields+
        "}} fragment CommitChecks on Commit {oid statusCheckRollup {state contexts(first:12) {totalCount nodes {"
        "...on CheckRun {name status conclusion} ...on StatusContext {context state}}}}}"},{"variables",variables}};
}

namespace {
std::string resultState(const std::string& state) {
    if(state=="SUCCESS")return "success";
    if(state=="ERROR" || state=="FAILURE" || state=="TIMED_OUT" || state=="STARTUP_FAILURE")return "failure";
    if(state=="PENDING" || state=="EXPECTED" || state=="QUEUED" || state=="IN_PROGRESS" ||
       state=="WAITING" || state=="REQUESTED")return "pending";
    if(state=="CANCELLED")return "cancelled";
    if(state=="NEUTRAL" || state=="SKIPPED")return "neutral";
    if(state=="ACTION_REQUIRED" || state=="STALE")return "attention";
    return "unknown";
}
Json oneCommit(const Json& item,const std::string& expected) {
    if(item.at("oid")!=expected)throw std::runtime_error("提交与检查结果不符");
    const auto& rollup=item.at("statusCheckRollup");
    if(rollup.is_null())return {{"state","none"}};
    const auto& contexts=rollup.at("contexts");
    const auto& nodes=contexts.at("nodes");
    const auto& count=contexts.at("totalCount");
    if(!nodes.is_array() || nodes.size()>12 || !count.is_number_integer() ||
       count.get<int64_t>()<int64_t(nodes.size()) || count.get<int64_t>()>2147483647)
        throw std::runtime_error("检查数量无效");
    if(count==0)return {{"state","none"}};
    Json checks=Json::array();
    for(const auto& node:nodes) {
        if(!node.is_object())continue;
        auto name=node.value("name",node.value("context",""));
        if(name.empty())continue;
        auto state=node.value("state",node.value("status",""));
        if(state=="COMPLETED" && node.contains("conclusion") && node.at("conclusion").is_string())
            state=node.at("conclusion").get<std::string>();
        checks.push_back({{"name",name},{"state",resultState(state)}});
    }
    // GitHub computes the overall result across all contexts, including
    // those outside the first twelve. Never infer success from a short page.
    return {{"state",resultState(rollup.at("state").get<std::string>())},{"total",count},{"items",checks}};
}
}
Json checkResults(const Json& q,const Json& response) {
    const auto& repo=response.at("data").at("repository");
    if(!repo.is_object())throw std::runtime_error("无法读取仓库检查，请核对权限");
    std::set<std::string> unavailable;
    if(response.contains("errors"))for(const auto& error:response.at("errors")) {
        const auto& path=error.at("path");
        if(!path.is_array() || path.size()<2 || path.at(0)!="repository")
            throw std::runtime_error("无法读取检查结果");
        unavailable.insert(path.at(1).get<std::string>());
    }
    Json result=Json::object();
    const auto& list=q.at("shas");
    for(size_t i=0;i<list.size();++i) {
        auto key="c"+std::to_string(i),id=list.at(i).get<std::string>();
        Json value={{"state","unknown"}};
        if(!unavailable.contains(key)) {
            try {value=oneCommit(repo.at(key),id);}
            catch(const Json::exception&){} // A deleted fork must not hide other commits.
            catch(const std::runtime_error&){}
        }
        result[id]=std::move(value);
    }
    return {{"checks",result}};
}
}
