#include "github.hpp"
#include <charconv>
#include <set>
#include <string_view>
#include <stdexcept>

namespace mygh {
namespace {
constexpr auto details=R"( fragment CommitChecks on Commit {
  oid statusCheckRollup { state contexts(first:100) { totalCount nodes {
    ... on CheckRun { id name status conclusion detailsUrl checkSuite { app { slug } } steps(first:100) {
      totalCount nodes { number name status conclusion secondsToCompletion }
    } }
    ... on StatusContext { id context state }
  } } }
})";
int pullNumber(const Json& q) {
    auto s=q.at("number").get<std::string>();
    int n=0;
    auto end=s.data()+s.size();
    auto parsed=std::from_chars(s.data(),end,n);
    if(parsed.ec!=std::errc{} || parsed.ptr!=end || n<=0 || s.front()=='0' || pullHead(q).empty())
        throw std::runtime_error("请核对拉取请求编号及来源");
    return n;
}
bool validOid(const std::string& s) {
    return s.size()==40 && s.find_first_not_of("0123456789abcdef")==s.npos;
}
}
// The query shape is fixed by the client. Only generated indices become
// aliases; the owner, name and immutable commit IDs are all GraphQL variables.
Json checkQuery(const Json& q) {
    auto repo=q.at("repo").get<std::string>();
    endpoint({{"op","repo"},{"repo",repo}});
    auto slash=repo.find('/');
    Json variables={{"owner",repo.substr(0,slash)},{"name",repo.substr(slash+1)}};
    if(q.at("op")=="pullChecks") {
        variables["number"]=pullNumber(q);
        std::string query=R"(query PullChecks($owner:String!,$name:String!,$number:Int!) {
          repository(owner:$owner,name:$name) {
            pullRequest(number:$number) {
              number state headRefOid headRefName headRepository { nameWithOwner }
              commits(last:1) { nodes { commit { ...CommitChecks } } }
            }
          }
        })";
        return {{"query",query+details},{"variables",variables}};
    }
    bool detailed=q.value("detailed",false);
    const auto& list=q.at("shas");
    if(!list.is_array() || list.empty() || list.size()>(detailed?1u:30u))throw std::runtime_error("检查列表大小无效");
    std::string args="$owner:String!,$name:String!",fields;
    std::set<std::string> seen;
    for(size_t i=0;i<list.size();++i) {
        auto id=list.at(i).get<std::string>();
        if(!validOid(id) || !seen.insert(id).second)
            throw std::runtime_error("检查列表提交 ID 无效或重复");
        auto key="c"+std::to_string(i);
        variables[key]=id;
        args+=",$"+key+":GitObjectID!";
        fields+=key+":object(oid:$"+key+"){...CommitChecks} ";
    }
    auto query="query ReviewChecks("+args+"){repository(owner:$owner,name:$name){"+fields+"}}";
    return {{"query",query+(detailed?details:
        " fragment CommitChecks on Commit {oid statusCheckRollup {state contexts(first:12) {totalCount nodes {"
        "...on CheckRun {name status conclusion} ...on StatusContext {context state}}}}}")},{"variables",variables}};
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
std::string nodeState(const Json& node) {
    auto state=node.value("state",node.value("status",""));
    if(state=="COMPLETED" && node.contains("conclusion") && node.at("conclusion").is_string())
        state=node.at("conclusion").get<std::string>();
    return resultState(state);
}
// Only first-party Actions jobs have rerun and step-link semantics. Keep
// their numeric IDs, never the integrator's URL or arbitrary redirect data.
void actionsJob(Json& out,const Json& node,const std::string& repo) {
    if(!node.contains("detailsUrl") || !node.at("detailsUrl").is_string() ||
       !node.contains("checkSuite") || !node.at("checkSuite").is_object())return;
    const auto& suite=node.at("checkSuite");
    if(!suite.contains("app") || !suite.at("app").is_object() || suite.at("app").value("slug","")!="github-actions")return;
    auto url=node.at("detailsUrl").get<std::string>();
    constexpr std::string_view host="https://github.com/",runs="/actions/runs/",jobs="/job/";
    if(!url.starts_with(host) || !sameRepo(repo,url.substr(host.size(),repo.size())))return;
    auto rest=std::string_view(url).substr(host.size()+repo.size());
    if(!rest.starts_with(runs))return;
    rest.remove_prefix(runs.size());
    auto slash=rest.find(jobs);
    if(slash==rest.npos)return;
    auto run=rest.substr(0,slash),job=rest.substr(slash+jobs.size());
    for(auto id:{run,job}) {
        int64_t value=0;
        auto end=id.data()+id.size();
        auto parsed=std::from_chars(id.data(),end,value);
        if(parsed.ec!=std::errc{} || parsed.ptr!=end || value<=0 || id.front()=='0')return;
    }
    out["run"]=std::string(run);out["job"]=std::string(job);
    out["completed"]=node.value("status","")=="COMPLETED";
}
void addDetails(Json& out,const Json& node,const std::string& repo) {
    actionsJob(out,node,repo);
    out["id"]=node.at("id").get<std::string>();
    if(!node.contains("steps") || node.at("steps").is_null())return;
    const auto& page=node.at("steps");
    const auto& nodes=page.at("nodes");
    const auto& count=page.at("totalCount");
    if(!nodes.is_array() || nodes.size()>100 || !count.is_number_integer() ||
       count.get<int64_t>()<int64_t(nodes.size()) || count.get<int64_t>()>2147483647)
        throw std::runtime_error("检查步骤数量无效");
    Json steps=Json::array();
    for(const auto& step:nodes) {
        Json row={{"name",step.at("name").get<std::string>()},{"state",nodeState(step)},
                  {"number",step.at("number").get<int>()}};
        auto seconds=step.find("secondsToCompletion");
        if(seconds!=step.end() && seconds->is_number_integer() && seconds->get<int64_t>()>=0 &&
           seconds->get<int64_t>()<=2147483647)row["seconds"]=*seconds;
        steps.push_back(std::move(row));
    }
    out["stepCount"]=count;
    out["steps"]=std::move(steps);
}
Json oneCommit(const Json& item,const std::string& expected,bool detailed,const std::string& repo) {
    if(item.at("oid")!=expected)throw std::runtime_error("提交与检查结果不符");
    const auto& rollup=item.at("statusCheckRollup");
    if(rollup.is_null())return {{"state","none"}};
    const auto& contexts=rollup.at("contexts");
    const auto& nodes=contexts.at("nodes");
    const auto& count=contexts.at("totalCount");
    if(!nodes.is_array() || nodes.size()>(detailed?100u:12u) || !count.is_number_integer() ||
       count.get<int64_t>()<int64_t(nodes.size()) || count.get<int64_t>()>2147483647)
        throw std::runtime_error("检查数量无效");
    if(count==0)return {{"state","none"}};
    Json checks=Json::array();
    for(const auto& node:nodes) {
        if(!node.is_object())continue;
        auto name=node.value("name",node.value("context",""));
        if(name.empty())continue;
        Json row={{"name",name},{"state",nodeState(node)}};
        if(detailed)addDetails(row,node,repo);
        checks.push_back(std::move(row));
    }
    // GitHub computes the overall result across all contexts, including
    // those outside the requested page. Never infer success from a short page.
    return {{"state",resultState(rollup.at("state").get<std::string>())},{"total",count},{"items",checks}};
}
}
Json checkResults(const Json& q,const Json& response) {
    const auto& repo=response.at("data").at("repository");
    if(!repo.is_object())throw std::runtime_error("无法读取仓库检查，请核对权限");
    if(q.at("op")=="pullChecks") {
        if(!response.value("errors",Json::array()).empty())throw std::runtime_error("无法完整读取检查，请核对权限后重试");
        const auto& pr=repo.at("pullRequest");
        if(pr.at("number")!=pullNumber(q))throw std::runtime_error("拉取请求编号不符");
        if(pr.at("state")!="OPEN" || pr.at("headRepository").is_null() ||
           !sameRepo(pr.at("headRepository").at("nameWithOwner"),q.at("headRepo")) ||
           pr.at("headRefName")!=q.at("headRef"))return {{"retired",true}};
        auto sha=pr.at("headRefOid").get<std::string>();
        const auto& commits=pr.at("commits").at("nodes");
        if(!validOid(sha) || !commits.is_array() || commits.size()!=1)throw std::runtime_error("无法确认拉取请求的最新提交");
        auto out=oneCommit(commits.at(0).at("commit"),sha,true,q.at("repo"));
        out["sha"]=sha;
        return out;
    }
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
            try {value=oneCommit(repo.at(key),id,q.value("detailed",false),q.at("repo"));}
            catch(const Json::exception&){} // A deleted fork must not hide other commits.
            catch(const std::runtime_error&){}
        }
        result[id]=std::move(value);
    }
    return {{"checks",result}};
}
}
