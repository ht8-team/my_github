#include "github.hpp"
#include "appearance.hpp"
#ifndef __ANDROID__
#include "git_http.hpp"
#include "fork.hpp"
#include "completion.hpp"
#endif
#include "ssh.hpp"
#include "login.hpp"
#include <curl/curl.h>
#include <git2.h>
#include <openssl/evp.h>
#include <chrono>
#include <algorithm>
#include <memory>
#include <stdexcept>

namespace mygh {
namespace {
struct Runtime {
    Runtime() {
        if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK || git_libgit2_init() < 0)
            throw std::runtime_error("无法初始化网络组件");
    }
    ~Runtime() { git_libgit2_shutdown(); curl_global_cleanup(); }
};
void init() { static Runtime runtime; }

size_t writeBody(char* data, size_t size, size_t count, void* context) {
    auto& body = *static_cast<std::string*>(context);
    const auto n = size * count;
    if (n > 8 * 1024 * 1024 - body.size()) return 0;
    try { body.append(data, n); return n; } catch (...) { return 0; }
}

template<class T> void option(CURL* c, CURLoption key, T arg) {
    if (curl_easy_setopt(c, key, arg) != CURLE_OK)
        throw std::runtime_error("无法应用连接设置");
}

void proxy(CURL* c, const Json& p) {
    const auto mode = p.value("mode", "direct");
    if (mode == "direct") {
        option(c, CURLOPT_PROXY, "");
        return;
    }
    if (mode != "http" && mode != "socks5") throw std::runtime_error("代理类型无效");
    const auto host = p.value("host", "");
    const auto port = p.value("port", 0);
    if (host.empty() || host.size() > 253 ||
        host.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-:[]") != std::string::npos ||
        (host.find(':') != std::string::npos && !(host.front() == '[' && host.back() == ']')) ||
        port < 1 || port > 65535) throw std::runtime_error("请检查代理主机和端口，IPv6 地址需使用方括号");
    const auto address = (mode == "http" ? "http://" : "socks5h://") + host + ":" + std::to_string(port);
    option(c, CURLOPT_NOPROXY, "");
    option(c, CURLOPT_PROXY, address.c_str());
    const auto user = p.value("user", "");
    const auto password = p.value("password", "");
    if (!password.empty() && user.empty()) throw std::runtime_error("请输入代理用户名");
    if (!user.empty()) {
        option(c, CURLOPT_PROXYUSERNAME, user.c_str());
        option(c, CURLOPT_PROXYPASSWORD, password.c_str());
        if (mode == "http") option(c, CURLOPT_PROXYAUTH, static_cast<long>(CURLAUTH_ANY));
    }
}

struct Response { Json data; long ms; };
enum class Target { Api, Device, Exchange, Log, Storage, Probe, State, Asset, AssetStorage };

struct AssetWriter {
    FILE* file;
    uint64_t expected, written=0;
    CURL* connection=nullptr;
    const std::atomic_bool* cancel=nullptr;
    static int progress(void* context,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
        auto signal=static_cast<AssetWriter*>(context)->cancel;
        return signal && signal->load()?1:0;
    }
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> hash{EVP_MD_CTX_new(),EVP_MD_CTX_free};
    static size_t write(char* data,size_t size,size_t count,void* context) {
        auto& self=*static_cast<AssetWriter*>(context);
        const auto n=size*count;
        long status=0;
        curl_easy_getinfo(self.connection,CURLINFO_RESPONSE_CODE,&status);
        if(status!=200)return n; // Redirects and error documents never enter the file.
        if(n>self.expected-self.written || fwrite(data,1,n,self.file)!=n ||
           !EVP_DigestUpdate(self.hash.get(),data,n))return 0;
        self.written+=n;
        return n;
    }
};
Response fetch(const Json& p, const std::string& path, const std::string& caFile, const std::string& post, Target target=Target::Api,
               std::string method="",AssetWriter* writer=nullptr) {
    const bool authenticated=target==Target::Api || target==Target::Log || target==Target::State || target==Target::Asset;
    init();
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> easy(curl_easy_init(), curl_easy_cleanup);
    CURL* c = easy.get();
    if (!c) throw std::runtime_error("网络初始化失败");
    const std::string token = authenticated?p.value("token", ""):"";
    if (authenticated && (token.empty() || token.size() > 1024 ||
        token.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") != std::string::npos))
        throw std::runtime_error("请输入有效的 GitHub 访问令牌");
    std::string body;
    const std::string url = (target==Target::Storage || target==Target::AssetStorage) ? path : (target==Target::Exchange ? exchangeOrigin() : target==Target::Device ? "https://github.com" : "https://api.github.com") + path;
    option(c, CURLOPT_URL, url.c_str());
    option(c, CURLOPT_FOLLOWLOCATION, 0L);
    option(c, CURLOPT_NETRC, static_cast<long>(CURL_NETRC_IGNORED));
    option(c, CURLOPT_SSL_VERIFYPEER, 1L);
    option(c, CURLOPT_SSL_VERIFYHOST, 2L);
    option(c, CURLOPT_NOSIGNAL, 1L);
    option(c, CURLOPT_CONNECTTIMEOUT_MS, 10000L);
    option(c, CURLOPT_TIMEOUT_MS, writer?1800000L:25000L);
    if(writer) {
        option(c,CURLOPT_NOPROGRESS,0L);
        option(c,CURLOPT_XFERINFOFUNCTION,&AssetWriter::progress);
        option(c,CURLOPT_XFERINFODATA,writer);
        option(c,CURLOPT_LOW_SPEED_LIMIT,1L);
        option(c,CURLOPT_LOW_SPEED_TIME,30L);
    }
    option(c, CURLOPT_USERAGENT, "MyGitHub-Native/" MYGH_VERSION);
    if(writer)writer->connection=c;
    option(c,CURLOPT_WRITEFUNCTION,writer?&AssetWriter::write:&writeBody);
    option(c,CURLOPT_WRITEDATA,writer?static_cast<void*>(writer):static_cast<void*>(&body));
    if (!caFile.empty()) option(c, CURLOPT_CAINFO, caFile.c_str());
    proxy(c, p);
    auto auth = !authenticated ? std::string(writer?"Accept: application/octet-stream":"Accept: application/json") : "Authorization: Bearer " + token;
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> headers(
        curl_slist_append(nullptr, auth.c_str()), curl_slist_free_all);
    if (!headers) throw std::bad_alloc();
    if(target==Target::Asset && !curl_slist_append(headers.get(),"Accept: application/octet-stream"))throw std::bad_alloc();
    if(method=="PUT" && post.empty() && !curl_slist_append(headers.get(),"Content-Length: 0"))throw std::bad_alloc();
    if (!post.empty()) {
        if (!curl_slist_append(headers.get(), target==Target::Device ? "Content-Type: application/x-www-form-urlencoded" : "Content-Type: application/json")) throw std::bad_alloc();
        option(c, CURLOPT_POSTFIELDS, post.c_str());
    }
    if (!method.empty()) option(c,CURLOPT_CUSTOMREQUEST,method.c_str());
    option(c, CURLOPT_HTTPHEADER, headers.get());
    const auto start = std::chrono::steady_clock::now();
    const CURLcode rc = curl_easy_perform(c);
    const long ms = static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count());
    long status = 0, connect = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_getinfo(c, CURLINFO_HTTP_CONNECTCODE, &connect);
    if (connect == 407) throw std::runtime_error("HTTP 代理认证失败 (407)");
    if(rc==CURLE_COULDNT_RESOLVE_PROXY)throw std::runtime_error("无法解析代理地址，请检查主机名");
    if(rc==CURLE_COULDNT_CONNECT && p.value("mode","direct")!="direct")
        throw std::runtime_error("无法连接代理，请检查主机、端口和网络");
    if(rc==CURLE_PROXY)throw std::runtime_error("代理握手失败，请检查代理类型及认证信息");
    if (rc == CURLE_OPERATION_TIMEDOUT) throw std::runtime_error("连接超时");
    if (rc == CURLE_PEER_FAILED_VERIFICATION) throw std::runtime_error("TLS 证书验证失败");
    if (rc == CURLE_WRITE_ERROR) throw std::runtime_error(writer?"附件大小异常或文件写入失败":"响应过大，无法预览");
    if (rc != CURLE_OK) throw std::runtime_error(std::string("连接失败 · ") + curl_easy_strerror(rc));
    if(target==Target::State && status==404)return {nullptr,ms};
    if(target==Target::Asset && status==302) {
        char* raw=nullptr;
        curl_easy_getinfo(c,CURLINFO_REDIRECT_URL,&raw);
        std::string location=raw?raw:"";
        if(!location.starts_with("https://release-assets.githubusercontent.com/") &&
           !location.starts_with("https://objects.githubusercontent.com/"))
            throw std::runtime_error("不支持此附件存储地址");
        auto result=fetch(p,location,caFile,"",Target::AssetStorage,"",writer);
        result.ms+=ms;
        return result;
    }
    if(target==Target::Log && status==302) {
        char* raw=nullptr;
        curl_easy_getinfo(c,CURLINFO_REDIRECT_URL,&raw);
        const std::string location=raw?raw:"";
        const auto end=location.find('/',8);
        if(!location.starts_with("https://") || end==std::string::npos)throw std::runtime_error("日志地址无效");
        const auto host=location.substr(8,end-8);
        if(host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-")!=std::string::npos ||
           !(host.ends_with(".blob.core.windows.net") || host.ends_with(".actions.githubusercontent.com")))
            throw std::runtime_error("不支持此日志存储服务");
        // Only a fresh, anonymous request may follow the short-lived storage link.
        auto result=fetch(p,location,caFile,"",Target::Storage);
        result.ms+=ms;
        return result;
    }
    if((path=="/user/repos" || (path.starts_with("/orgs/") && path.ends_with("/repos"))) && !post.empty()) {
        if(status==403)throw std::runtime_error("无法创建仓库 (403)，请核对组织建仓权限、Token 权限或 OAuth 登录时的「仓库读写和通知」选项");
        if(status==422)throw std::runtime_error("请检查仓库是否重名、名称是否合法及组织规则 (422)");
        if(status>=200 && status<300 && status!=201)throw std::runtime_error("未收到 GitHub 创建仓库的确认");
    }
    if(status==404)throw std::runtime_error("找不到内容，或当前账号无权访问 (404)");
    if(status==429)throw std::runtime_error("请求过于频繁，请稍后重试 (429)");
    if (status == 409) throw std::runtime_error("状态或提交已变化，请刷新后核对 (409)");
    if (status == 422) throw std::runtime_error("操作不符合仓库规则或参数无效 (422)");
    if (status == 401) throw std::runtime_error("令牌无效或已过期 (401)");
    if (status == 403) throw std::runtime_error("权限不足或请求受限 (" + std::to_string(status) + ")");
    if (status < 200 || status >= 300) throw std::runtime_error("GitHub HTTP " + std::to_string(status));
    if(method=="POST" && (path.ends_with("/rerun") || path.ends_with("/rerun-failed-jobs")) && status!=201)
        throw std::runtime_error("GitHub 未确认重新运行，请先刷新检查结果");
    if(writer) {
        if(status!=200)throw std::runtime_error("附件响应不完整");
        return {nullptr,ms};
    }
    if(target==Target::Log || target==Target::Storage) {
        if(body.find('\0')!=std::string::npos)throw std::runtime_error("日志不是文本");
        return {Json::parse(Json(body).dump(-1,' ',false,Json::error_handler_t::replace)),ms};
    }
    return {body.empty()?Json::object():Json::parse(body), ms};
}
} // namespace

void initializeNetwork() { init(); }
void configureProxy(CURL* handle,const Json& p) { proxy(handle,p); }

#ifndef __ANDROID__
// Called only after the desktop publish operation has verified the account,
// explicit confirmation and absence of origin. Never follow a returned Git URL.
void createEmptyRepository(const Json& p,const std::string& name,const std::string& description,
                           bool personal,bool privateRepo,const std::string& ownerId,const std::string& caFile) {
    auto slash=name.find('/');
    auto owner=name.substr(0,slash);
    auto path=personal?"/user/repos":"/orgs/"+owner+"/repos";
    Json body={{"name",name.substr(slash+1)},{"description",description},{"private",privateRepo},{"auto_init",false}};
    auto created=fetch(p,path,caFile,body.dump()).data;
    auto matches=[&](const Json& data){
        return data.at("id").is_number_unsigned() && data.at("id")!=0 && data.at("full_name")==name &&
            data.at("private")==privateRepo && data.at("visibility")== (privateRepo?"private":"public") &&
            data.at("owner").at("login")==owner && data.at("owner").at("id").dump()==ownerId;
    };
    if(!matches(created))throw std::runtime_error("GitHub 返回的仓库、所有者或可见性与确认内容不符");
    auto current=fetch(p,"/repos/"+name,caFile,"").data;
    if(!matches(current) || current.at("id")!=created.at("id"))
        throw std::runtime_error("仓库身份或可见性发生变化");
}
#endif

std::string blobId(const std::string& data) {
    init();
    git_oid oid{};
    if (git_odb_hash(&oid, data.data(), data.size(), GIT_OBJECT_BLOB) != 0)
        throw std::runtime_error("Git 对象计算失败");
    char id[41]{};
    git_oid_tostr(id, sizeof id, &oid);
    return id;
}

Json download(const Json& p,const Json& asset,FILE* destination,const std::string& caFile,const std::atomic_bool* cancel) {
    try {
        if(!destination || p.value("id","").empty() || asset.value("op","")!="asset" ||
           !asset.at("size").is_number_integer() || asset.at("size").get<int64_t>()<0)
            throw std::runtime_error("请重新选择附件和保存位置");
        AssetWriter sink{destination,asset.at("size").get<uint64_t>()};
        sink.cancel=cancel;
        if(!sink.hash || !EVP_DigestInit_ex(sink.hash.get(),EVP_sha256(),nullptr))
            throw std::runtime_error("无法初始化文件校验");
        fetch(p,endpoint(asset),caFile,"",Target::Asset,"",&sink);
        unsigned char hash[EVP_MAX_MD_SIZE];
        unsigned int n=0;
        if(sink.written!=sink.expected || fflush(destination)!=0 ||
           !EVP_DigestFinal_ex(sink.hash.get(),hash,&n))throw std::runtime_error("附件不完整或写入失败");
        std::string actual="sha256:";
        constexpr char hex[]="0123456789abcdef";
        for(unsigned i=0;i<n;++i){actual+=hex[hash[i]>>4];actual+=hex[hash[i]&15];}
        auto digest=asset.value("digest","");
        if(!digest.empty() && actual!=digest)throw std::runtime_error("附件摘要校验失败");
        return {{"ok",true},{"digest",actual},{"verified",!digest.empty()}};
    } catch(const Json::exception&) {return {{"ok",false},{"error","附件信息无效"}};}
      catch(const std::exception& e) {return {{"ok",false},{"error",e.what()}};}
}

Json execute(const Json& p, const Json& q, const std::string& caFile) {
    try {
        const auto op = q.at("op").get<std::string>();
        const auto id = p.value("id", "");
        if(op=="proxyCheck" || op=="routeCheck") {
            if(op=="proxyCheck" && p.value("mode","")!="http" && p.value("mode","")!="socks5")
                throw std::runtime_error("请选择 HTTP 或 SOCKS5 代理");
            const auto result=fetch(p,"/rate_limit",caFile,"",Target::Probe);
            if(!result.data.contains("resources"))throw std::runtime_error("GitHub API 响应异常");
            return {{"ok",true},{"ms",result.ms}};
        }
        if (p.contains("sshRepo")) {
            if (op!="check" && op!="repos") throw std::runtime_error("此操作需要使用 GitHub 账号或 Token 登录");
            init();
            return sshBranches(p);
        }
        if(op=="appearance") {
            Json choices=Json::array();
            for(int i=0;i<int(appearance::styles.size());++i) {
                auto c=appearance::colors(i,q.value("night",false));
                choices.push_back({{"name",appearance::styles[i].name},{"canvas",c.canvas},{"paper",c.paper},
                    {"link",c.link},{"selection",c.selection},{"action",c.action}});
            }
            return {{"ok",true},{"choices",std::move(choices)}};
        }
        if(op=="loginConfig")return {{"ok",true},{"client",defaultClient()},{"origin",exchangeOrigin()}};
        if(op=="browserStart") {
            init();
            return beginBrowserLogin(q.value("privateRepos",false),q.value("notifications",false));
        }
        if(op=="browserCancel") {
            cancelBrowserLogin(q.value("session",""));
            return {{"ok",true}};
        }
        if(op=="browserPoll") {
            auto form=readCallback(q.value("session",""));
            if(form.value("pending",false))return form;
            const auto result=fetch(p,"/exchange",caFile,form.dump(),Target::Exchange);
            auto token=result.data.value("access_token","");
            if(token.empty())throw std::runtime_error("未能完成网页登录，请重试");
            return {{"ok",true},{"token",token}};
        }
        if (op == "authorize") {
            auto target=authorizationTarget(q.value("link",""),p.value("login",""));
            return {{"ok",true},{"url",target.url},{"clientId",target.clientId}};
        }
        if (op == "deviceStart" || op == "devicePoll") {
            auto client=q.value("client","");
            checkClient(client);
            const bool start=op=="deviceStart";
            std::string form="client_id="+encode(client);
            if(start) form+="&scope="+encode(q.value("privateRepos",false)
                ? "read:user repo notifications" : q.value("notifications",false)?"read:user notifications":"read:user");
            else form+="&grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code&device_code="+
                encode(q.at("device").get<std::string>());
            const auto result=fetch(p,start?"/login/device/code":"/login/oauth/access_token",caFile,form,Target::Device);
            auto out=deviceResult(result.data,start,std::clamp(q.value("interval",5),1,900));
            out["ok"]=true;
            return out;
        }
#ifndef __ANDROID__
        if(op=="commitCoauthor") {
            if(id.empty())throw std::runtime_error("请先验证账号");
            auto login=q.at("username").get<std::string>();
            auto result=fetch(p,"/graphql",caFile,coauthorQuery(login).dump());
            auto out=coauthorResult(result.data,login,id);
            out["ok"]=true;
            return out;
        }
        if(op=="commitIssues" || op=="commitMentions") {
            if(id.empty())throw std::runtime_error("请先验证账号");
            auto repo=q.at("repo").get<std::string>();
            if(githubRepository(repo)!=repo)throw std::runtime_error("仓库名称无效");
            // Only fetch a bounded repository directory. Never send the draft,
            // search text, local path or cursor position to GitHub.
            bool users=op=="commitMentions";
            auto result=users?fetch(p,"/graphql",caFile,mentionQuery(repo).dump()):
                fetch(p,"/repos/"+repo+"/issues?state=all&sort=updated&direction=desc&per_page=100",caFile,"");
            auto out=commitReferences(result.data,users,p.value("login",""));
            out["ok"]=true;
            return out;
        }
        if(op=="forkInfo") {
            auto origin=q.at("repo").get<std::string>();
            if(githubRepository(origin)!=origin)throw std::runtime_error("请核对 origin");
            const auto result=fetch(p,"/repos/"+origin,caFile,"",p.empty()?Target::Probe:Target::Api);
            return {{"ok",true},{"parent",forkParent(origin,result.data)}};
        }
#endif
        if(op=="reviewPulls" || op=="reviewPull") {
            // Public repositories are also usable without a signed-in account.
            // Never silently drop credentials on an authenticated request.
            const auto result=fetch(p,endpoint(q),caFile,"",p.empty()?Target::Probe:Target::Api);
            auto out=render(q,result.data);
            out["ok"]=true;out["ms"]=result.ms;
            return out;
        }
        if (op != "check" && id.empty()) throw std::runtime_error("请先验证账号");
        if(op=="publishOwners") {
            auto data=fetch(p,"/user/orgs?per_page=100",caFile,"").data;
            if(!data.is_array())throw std::runtime_error("无法读取组织列表");
            Json orgs=Json::array();
            for(auto& org:data) {
                auto login=org.at("login").get<std::string>();
                if(login.empty() || login.size()>39 || !org.at("id").is_number_unsigned() ||
                   login.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-")!=login.npos)continue;
                orgs.push_back({{"login",login},{"id",org.at("id").dump()}});
            }
            std::sort(orgs.begin(),orgs.end(),[](const Json& a,const Json& b){return a.at("login")<b.at("login");});
            return {{"ok",true},{"orgs",orgs}};
        }
        if(op=="reviewChecks" || op=="pullChecks") {
            auto result=fetch(p,"/graphql",caFile,checkQuery(q).dump());
            auto out=checkResults(q,result.data);
            out["ok"]=true;out["ms"]=result.ms;
            return out;
        }
        if(op=="asset")throw std::runtime_error("请先选择保存位置");
        if(op=="repoTools") {
            Json state=Json::object();
            long ms=0;
            for(auto kind:{"starState","watchState"}) {
                auto query=q;
                query["op"]=kind;
                try {
                    auto result=fetch(p,endpoint(query),caFile,"",Target::State);
                    ms+=result.ms;
                    if(query["op"]=="starState")state["starred"]=!result.data.is_null();
                    else state["watching"]=!result.data.is_null() && result.data.value("subscribed",false);
                } catch(const std::runtime_error&) {
                    if(state.empty() && query["op"]=="watchState")throw;
                }
            }
            auto out=render(q,state);
            out["ok"]=true;
            out["ms"]=ms;
            return out;
        }
        if(op=="mutate" || op=="createIssue" || op=="rerunCheck") {
            if(q.value("confirmedId","")!=id)throw std::runtime_error("请重新确认操作账号");
            const auto user=fetch(p,"/user",caFile,"");
            if(std::to_string(user.data.at("id").get<uint64_t>())!=id)
                throw std::runtime_error("账号身份变化，已取消操作");
        }
        if(op=="rerunCheck") {
            auto scope=q.at("scope").get<std::string>();
            if(scope!="job" && scope!="failed" && scope!="workflow")throw std::runtime_error("请重新选择运行范围");
            auto inspect=q;inspect["op"]="pullChecks";
            auto fresh=checkResults(inspect,fetch(p,"/graphql",caFile,checkQuery(inspect).dump()).data);
            if(fresh.value("retired",false) || fresh.at("sha")!=q.at("sha") || !fresh.contains("items"))
                throw std::runtime_error("拉取请求已变化，请刷新后重新确认");
            // Re-derive both paths from the current trusted Actions result.
            // The UI cannot supply an arbitrary REST endpoint or numeric ID.
            auto& items=fresh.at("items");
            auto match=std::find_if(items.begin(),items.end(),[&](const Json& item){
                return item.value("completed",false) && item.at("id")==q.at("check") &&
                    item.at("job")==q.at("job") && item.at("run")==q.at("run") &&
                    item.at("name")==q.at("name");
            });
            if(match==items.end())throw std::runtime_error("任务已更新或尚未完成，请先刷新");
            auto root=endpoint({{"op","repo"},{"repo",q.at("repo")}})+"/actions/";
            auto jobPath=root+"jobs/"+match->value("job","");
            auto runPath=root+"runs/"+match->value("run","");
            auto job=fetch(p,jobPath,caFile,"").data;
            if(job.at("id").dump()!=match->value("job","") || job.at("run_id").dump()!=match->value("run","") ||
               job.at("node_id")!=match->at("id") || job.at("head_sha")!=fresh.at("sha") ||
               job.at("status")!="completed" || job.value("run_attempt",0)<1)
                throw std::runtime_error("无法确认原任务及提交，请刷新后重试");
            auto run=fetch(p,runPath,caFile,"").data;
            if(run.at("id")!=job.at("run_id") || run.at("head_sha")!=fresh.at("sha") ||
               run.at("status")!="completed" || run.at("run_attempt")!=job.at("run_attempt"))
                throw std::runtime_error("工作流仍在执行或已重跑，请刷新后确认");
            if(scope=="failed" && run.at("conclusion")!="failure" && run.at("conclusion")!="timed_out")
                throw std::runtime_error("当前工作流没有可重跑的失败任务");
            auto path=scope=="job"?jobPath+"/rerun":runPath+(scope=="failed"?"/rerun-failed-jobs":"/rerun");
            fetch(p,path,caFile,"{}",Target::Api,"POST");
            return {{"ok",true},{"accepted",true}};
        }
        if(op=="mutate") {
            const auto action=q.at("action").get<std::string>();
            if(action=="readPage") {
                const auto& threads=q.at("threads");
                if(!threads.is_array() || threads.empty() || threads.size()>30)
                    throw std::runtime_error("请刷新通知列表");
                std::vector<std::string> paths;
                for(const auto& thread:threads) {
                    auto path=mutation({{"action","read"},{"number",thread}}).path;
                    if(std::find(paths.begin(),paths.end(),path)==paths.end())paths.push_back(path);
                }
                size_t done=0;
                for(const auto& path:paths) {
                    try {fetch(p,path,caFile,"",Target::Api,"PATCH");++done;}
                    catch(const std::runtime_error& e) {
                        return {{"ok",false},{"completed",done},{"error","已确认 "+std::to_string(done)+"/"+
                            std::to_string(paths.size())+" 条。请刷新后再试 · "+e.what()}};
                    }
                }
                return {{"ok",true},{"completed",done}};
            }
            const auto write=mutation(q);
            if(action=="approve" || action=="changes" || action=="merge" || action=="inline") {
                auto latest=q;
                latest["op"]="pull";
                auto pr=fetch(p,endpoint(latest),caFile,"").data;
                if(pr.at("state")!="open" || pr.at("head").at("sha")!=q.at("sha"))
                    throw std::runtime_error("PR 已更新或关闭，请刷新后重新审查");
            }
            auto result=fetch(p,write.path,caFile,write.body.is_null()?"":write.body.dump(),Target::Api,write.method);
            if(action=="merge" && !result.data.value("merged",false))
                throw std::runtime_error("未完成合并，请检查仓库规则");
            if(action=="editFile" || action=="createFile") {
                if(!result.data.contains("commit") || !result.data.at("commit").contains("sha"))
                    throw std::runtime_error("无法核对提交结果，请先刷新仓库");
                return {{"ok",true},{"commit",result.data.at("commit").at("sha")},{"ms",result.ms}};
            }
            return {{"ok",true},{"ms",result.ms}};
        }
        std::string post;
        if (op == "createIssue") {
            if (q.value("confirmedId", "") != id) throw std::runtime_error("请确认发布账号");
            const auto title = q.value("title", ""), body = q.value("body", "");
            if (title.find_first_not_of(" \t\r\n") == std::string::npos || title.size() > 1024 || body.size() > 64000)
                throw std::runtime_error("请检查标题和正文长度");
            post = Json{{"title", title}, {"body", body}}.dump();
        }
        if(op=="diff" || op=="patch") {
            auto pull=q;
            pull["op"]="pull";
            auto sha=q.at("sha").get<std::string>();
            auto checkHead=[&] {
                auto pr=fetch(p,endpoint(pull),caFile,"");
                if(sha.empty() || pr.data.at("head").at("sha")!=sha)
                    throw std::runtime_error("PR 已更新，请返回详情重新打开变更");
                return pr.ms;
            };
            auto elapsed=checkHead();
            auto files=fetch(p,endpoint(q),caFile,"");
            elapsed+=checkHead();
            auto out=render(q,files.data);
            if(op=="diff" && !files.data.empty())out["viewedHead"]=sha;
            out["ms"]=elapsed+files.ms;
            out["ok"]=true;
            return out;
        }
        if(op=="jobs") {
            auto detail=q;
            detail["op"]="run";
            auto run=fetch(p,endpoint(detail),caFile,"");
            auto jobs=fetch(p,endpoint(q),caFile,"");
            auto view=q;
            view["status"]=run.data.at("status");
            view["branch"]=run.data.at("head_branch");
            view["head"]=run.data.at("head_sha");
            auto out=render(view,jobs.data);
            out["ok"]=true;
            out["ms"]=run.ms+jobs.ms;
            return out;
        }
        const auto res = fetch(p, endpoint(q), caFile, post,op=="log"?Target::Log:Target::Api);
        if(op=="log")return {{"ok",true},{"text",res.data},{"ms",res.ms}};
        Json out;
        if (op == "check") {
            const auto actual = std::to_string(res.data.at("id").get<uint64_t>());
            if (!id.empty() && id != actual) throw std::runtime_error("身份不符，请作为新账号添加");
            out = {{"login", res.data.at("login").get<std::string>()}, {"id", actual}};
        } else if (op == "createIssue") {
            out = {{"url", res.data.at("html_url")}};
        } else out = render(q, res.data);
        out["ms"] = res.ms;
        out["ok"] = true;
        return out;
    } catch (const Json::exception&) {
        return {{"ok", false}, {"error", "无法解析请求或 GitHub 响应"}};
    } catch (const std::exception& e) {
        return {{"ok", false}, {"error", e.what()}};
    }
}
} // namespace mygh
