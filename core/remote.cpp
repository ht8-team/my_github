#include "git_http.hpp"
#include "fork.hpp"
#include "git_handles.hpp"
#include "local.hpp"
#include "large_files.hpp"
#include "tags.hpp"
#include "new_repository.hpp"
#include "worktrees.hpp"
#include <filesystem>
#include <string_view>

namespace mygh {
using namespace gitdetail;
std::string pullCacheRef(const Json& q) {
    auto number=q.at("number").get<std::string>();
    if(number.empty() || number.size()>20 || number.front()=='0' || number.find_first_not_of("0123456789")!=number.npos)
        throw std::runtime_error("拉取请求编号无效");
    if(q.contains("parent")) {
        const auto& parent=q.at("parent");
        checkParent(q.at("repo").get<std::string>(),parent);
        return "refs/mygithub/pulls/parents/"+parent.value("originId","")+"-"+parent.value("id","")+"/"+number;
    }
    return "refs/mygithub/pulls/"+number;
}
namespace {
// An unreadable, SSH, push-only or partially configured origin is not an
// invitation to publish. Include inherited values and stray tracking refs.
bool noOrigin(git_repository* repo) {
    Handle<git_config,git_config_free> config;
    if(git_repository_config_snapshot(config.out(),repo)<0)return false;
    auto found=[](const git_config_entry*,void*) -> int {return 1;};
    if(git_config_foreach_match(config,"^remote[.]origin[.]",found,nullptr)!=0)return false;
    Handle<git_reference_iterator,git_reference_iterator_free> refs;
    if(git_reference_iterator_glob_new(refs.out(),repo,"refs/remotes/origin/*")<0)return false;
    const char* name=nullptr;
    return git_reference_next_name(&name,refs)==GIT_ITEROVER;
}
std::string originName(git_repository* repo,bool push) {
    Handle<git_config,git_config_free> config;
    check(git_repository_config_snapshot(config.out(),repo));
    int urls=0;
    auto count=[](const git_config_entry*,void* data)->int {++*static_cast<int*>(data);return 0;};
    check(git_config_foreach_match(config,"^remote[.]origin[.]url$",count,&urls));
    if(urls!=1)throw std::runtime_error("请核对 origin 的唯一 GitHub HTTPS 地址");
    const char* value=nullptr;
    check(git_config_get_string(&value,config,"remote.origin.url"),"请先配置 origin 的 GitHub HTTPS 地址");
    std::string url=value;
    if(!url.starts_with("https://github.com/"))throw std::runtime_error("仅支持 GitHub HTTPS 类型的 origin");
    auto name=githubRepository(url);
    if(githubRepository(name)!=name)throw std::runtime_error("origin 仓库名有歧义");
    if(push) {
        int targets=0;
        if(git_config_foreach_match(config,"^remote[.]origin[.]pushurl$",count,&targets)!=0 || targets)
            throw std::runtime_error("origin 设置了独立推送地址，请核对 Git 配置");
    }
    return name;
}
void verify(const std::string& folder,const Json& version,bool clean,bool publishing=false) {
    auto current=local(folder,{{"op","changes"}});
    if(!current.value("ok",false) || current.at("version")!=version)
        throw std::runtime_error("工作区、分支或索引已变化，请刷新后重试");
    // local() opened a fresh repository after the network request. Do not
    // rely exclusively on the configuration cached by the original handle.
    if(publishing && !current.at("origin").value("canPublish",false))
        throw std::runtime_error("远程配置或仓库状态已变化，请刷新后核对");
    if(clean && !current.at("rows").empty())throw std::runtime_error("存在本地变更，请先提交或移走文件再拉取");
}
// Re-resolve both numeric identities and the parent before accepting a
// target. Metadata never supplies a transport URL or changes a push remote.
std::string verifiedContributionRepo(const Json& q,GitHttp& http) {
    auto origin=q.at("repo").get<std::string>();
    if(!q.contains("parent"))return origin;
    const auto& parent=q.at("parent");
    checkParent(origin,parent);
    auto result=execute(http.profile,{{"op","forkInfo"},{"repo",origin}},http.caFile);
    if(!result.value("ok",false) || result.at("parent")!=parent)
        throw std::runtime_error("无法确认上游仓库，请在仓库设置中重新检查 Fork");
    http.check(0,"");
    return parent.value("repo","");
}
// Download just one advertised ref. Never update user branches, tracking
// refs, tags or FETCH_HEAD when reviewing a PR or selecting a fork base.
Json fetchContribution(git_repository* repo,git_remote* server,git_fetch_options& fetch,GitHttp& http,
               const std::string& folder,const Json& q) {
    bool base=q.at("op")=="fetchParentBase";
    auto number=base?std::string():q.at("number").get<std::string>();
    auto cache=base?parentBaseRef(q.value("repo",""),q.at("parent")):pullCacheRef(q);
    auto source=base?"refs/heads/"+q.at("parent").value("branch",""):"refs/pull/"+number+"/head";
    if(!q.value("confirmed",false) || q.value("confirmedId","")!=http.profile.value("id",""))
        throw std::runtime_error("请重新确认检出的账号和拉取请求");
    if(!base && q.value("sha","").size()!=GIT_OID_HEXSZ)throw std::runtime_error("请刷新并核对目标提交");
    char* spec=source.data();git_strarray specs{&spec,1};
    fetch.download_tags=GIT_REMOTE_DOWNLOAD_TAGS_NONE;
    http.check(git_remote_download(server,&specs,&fetch),base?"无法抓取上游默认分支，请核对权限和 Fork 设置":"无法抓取拉取请求，请检查 GitHub 权限和 PR 状态");
    const git_remote_head** heads=nullptr;
    size_t count=0;
    check(git_remote_ls(&heads,&count,server));
    git_oid expected{};
    for(size_t i=0;i<count;++i)
        if(source==heads[i]->name && !heads[i]->symref_target){expected=heads[i]->oid;break;}
    auto sha=oid(&expected);
    if(git_oid_is_zero(&expected) || (!base && sha!=q.value("sha","")))
        throw std::runtime_error(base?"上游默认分支不可用，请重新检查 Fork":"远程 PR 提交已变化，请刷新后重新选择");
    Commit commit;
    check(git_commit_lookup(commit.out(),repo,&expected),"未获取到对应的提交");
    auto target=verifiedContributionRepo(q,http);
    if(!base) {
        auto latest=execute(http.profile,{{"op","reviewPull"},{"repo",target},{"number",number}},http.caFile);
        if(!latest.value("ok",false))return latest;
        if(latest.at("pull").value("sha","")!=sha)throw std::runtime_error("PR 已更新，请刷新后重新选择");
    }
    http.check(0,"");
    verify(folder,q.at("version"),false);
    Handle<git_repository,git_repository_free> fresh;
    check(git_repository_open_ext(fresh.out(),folder.c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
    if(originName(fresh,false)!=q.value("repo",""))throw std::runtime_error("origin 已发生变化");
    Ref ref;
    check(git_reference_create(ref.out(),repo,cache.c_str(),&expected,1,base?"fetch parent base":"fetch pull request"),"无法保存本地引用");
    return {{"ok",true},{"sha",sha}};
}
// Compare only names already pending on this client, against the existing
// advertisement. An annotated tag's peeled commit is not its direct object.
static Json confirmedTags(git_remote* remote,const Json& pending) {
    Json found=Json::object();
    const git_remote_head** heads=nullptr;
    size_t count=0;
    if(!pending.is_object() || pending.empty() || git_remote_ls(&heads,&count,remote)<0)return found;
    constexpr std::string_view prefix="refs/tags/";
    for(size_t i=0;i<count;++i) {
        const auto* head=heads[i];
        if(!head || !head->name || head->symref_target)continue;
        std::string_view ref=head->name;
        if(!ref.starts_with(prefix) || ref.ends_with("^{}"))continue;
        std::string name(ref.substr(prefix.size()));
        auto it=pending.find(name);
        if(it!=pending.end() && *it==oid(&head->oid))found[name]=*it;
    }
    return found;
}
// Re-open after the network round trip. The original handle can cache the
// branch config even if another client retargeted it while we were waiting.
void verifyDestination(const std::string& folder,const Json& request,bool push) {
    Handle<git_repository,git_repository_free> fresh;
    check(git_repository_open_ext(fresh.out(),folder.c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
    auto branch=request.at("version").value("branch","");
#ifdef _WIN32
    if(request.contains("commitCheckout") && checkoutReference(folder)!=request.at("commitCheckout"))
        throw std::runtime_error("提交后的工作树已变化，请手动核对并推送");
#endif
    auto target=originBranch(fresh,branch);
    if(originName(fresh,push)!=request.value("repo","") || target.empty() ||
       target!=request.value("originBranch",branch) || git_repository_state(fresh)!=GIT_REPOSITORY_STATE_NONE)
        throw std::runtime_error("仓库或跟踪分支已变化，请刷新后重新核对");
}
Json fastForward(git_repository* repo,const std::string& folder,const Json& request,GitHttp& http,git_remote* remote) {
    // Use only a tip advertised by this fetch, never a stale tracking ref.
    const git_remote_head** heads=nullptr;
    size_t n=0;
    check(git_remote_ls(&heads,&n,remote));
    const git_oid* target=nullptr;
    for(size_t i=0;i<n;++i)if(http.ref==heads[i]->name)target=&heads[i]->oid;
    if(!target)throw std::runtime_error("远程没有所选分支，无法拉取");
    if(request.contains("reviewedTip") && request.at("reviewedTip")!=oid(target))
        throw std::runtime_error("远程提交在预览后已变化，已抓取但未更新本地分支。请重新预览");
    auto localRef="refs/heads/"+request.at("version").value("branch","");
    verifyDestination(folder,request,false);
    git_oid original{};
    check(git_oid_fromstr(&original,http.head.c_str()));
    if(git_oid_equal(target,&original) || git_graph_descendant_of(repo,&original,target)==1)return {{"ok",true}};
    if(git_graph_descendant_of(repo,target,&original)!=1)
        throw std::runtime_error("分支已分叉，抓取已完成。请先合并或变基，工作区未改动");
    Handle<git_transaction,git_transaction_free> tx;
    check(git_transaction_new(tx.out(),repo));
    check(git_transaction_lock_ref(tx,"HEAD"),"无法锁定 HEAD");
    check(git_transaction_lock_ref(tx,localRef.c_str()),"分支正被其他 Git 操作使用");
    verify(folder,request.at("version"),true);
    verifyDestination(folder,request,false);
    if(git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE || git_repository_head_detached(repo)!=0)
        throw std::runtime_error("当前仓库状态无法快进拉取");
    Commit dest;
    check(git_commit_lookup(dest.out(),repo,target));
    check(git_transaction_set_target(tx,localRef.c_str(),target,nullptr,"pull origin: fast-forward"));
    git_checkout_options options=GIT_CHECKOUT_OPTIONS_INIT;
    options.checkout_strategy=GIT_CHECKOUT_SAFE|GIT_CHECKOUT_DONT_OVERWRITE_IGNORED;
    http.check(0,"");
    LfsSwitch lfs(request);
    check(lfs.checkout(repo,dest,options),"本地文件阻止快进，请检查工作区");
    check(git_transaction_commit(tx),"已检出文件但更新分支失败，请检查磁盘和工作区");
    Json result={{"ok",true}};
    lfs.complete(repo,result);
    return result;
}
}
// Only accept the standard origin mapping. An absent upstream means the
// local branch name, but a partial or ambiguous upstream must not imply one.
std::string originBranch(git_repository* repo,const std::string& localBranch) {
    if(!validBranchName(localBranch))return {};
    Handle<git_config,git_config_free> config;
    Handle<git_config_iterator,git_config_iterator_free> options;
    if(git_repository_config_snapshot(config.out(),repo) || git_config_iterator_new(options.out(),config))return {};
    auto prefix="branch."+localBranch+".";
    auto remoteKey=prefix+"remote",mergeKey=prefix+"merge",pushKey=prefix+"pushremote";
    bool remote=false,fetch=false;
    std::string target;
    git_config_entry* entry=nullptr;
    int rc;
    while(!(rc=git_config_next(&entry,options))) {
        std::string_view key=entry->name;
        std::string_view value=entry->value?entry->value:"";
        if(key==remoteKey) {
            if(remote || value!="origin")return {};
            remote=true;
        } else if(key==mergeKey) {
            if(!target.empty() || !value.starts_with("refs/heads/"))return {};
            target=value.substr(11);
            if(!validBranchName(target))return {};
        } else if(key=="remote.origin.fetch") {
            if(fetch || (value!="+refs/heads/*:refs/remotes/origin/*" && value!="refs/heads/*:refs/remotes/origin/*"))return {};
            fetch=true;
        } else if((key==pushKey || key=="remote.pushdefault") && value!="origin")return {};
        else if(key=="remote.origin.push")return {};
    }
    if(rc!=GIT_ITEROVER || (remote ? target.empty() || !fetch : !target.empty()))return {};
    return remote?target:localBranch;
}
Json originState(git_repository* repo,const std::string& branch,const std::string& head) {
    Json result=Json::object();
    try {result["repo"]=originName(repo,false);}
    catch(const std::runtime_error&){
        if(!head.empty() && git_repository_head_detached(repo)==0 &&
           git_repository_state(repo)==GIT_REPOSITORY_STATE_NONE && noOrigin(repo))result["canPublish"]=true;
        return result;
    }
    if(head.empty() || git_repository_head_detached(repo)!=0)return result;
    auto destination=originBranch(repo,branch);
    if(destination.empty()){result["syncBlocked"]=true;return result;}
    if(destination!=branch)result["branch"]=destination;
    git_oid localId{},other{};
    size_t ahead=0,behind=0;
    auto lookup=git_reference_name_to_id(&other,repo,("refs/remotes/origin/"+destination).c_str());
    if(!git_oid_fromstr(&localId,head.c_str()) && !lookup &&
       !git_graph_ahead_behind(&ahead,&behind,repo,&localId,&other)) {
        result["ahead"]=ahead;result["behind"]=behind;
    }
    // A known default remote branch distinguishes a fresh local topic from
    // an origin that has never been fetched in this checkout.
    if(destination==branch && lookup==GIT_ENOTFOUND && !git_reference_name_to_id(&other,repo,"refs/remotes/origin/HEAD"))
        result["publish"]=true;
    return result;
}
Json remote(const std::string& folder,const Json& p,const Json& q,Transfer& progress,const std::string& caFile) {
    std::string stage,target;
    const char* fetchIssue=nullptr;
    auto failure=[&](std::string message)->Json {
        if(stage=="creating")message+="。未确认创建结果，请先在 GitHub 核对 "+target+"，未推送。";
        if(stage=="created")message+="。已创建 "+target+"，请检查本地 origin，未推送。";
        if(stage=="linked")message+="。已创建 "+target+" 并设置 origin，请抓取后核对分支。";
        Json result={{"ok",false},{"error",message},{"stage",stage}};
        if(fetchIssue)result["fetchIssue"]=fetchIssue;
        return result;
    };
    try {
        initializeNetwork();
        auto op=q.at("op").get<std::string>();
        bool tag=op=="pushTag",review=op=="fetchPull" || op=="fetchParentBase",publish=op=="publishRepository";
        bool clone=op=="clone",push=op=="push" || tag || publish,pull=op=="pull";
        bool lfs=false;
#ifdef _WIN32
        lfs=op=="fetchLfs";
#endif
        if(!clone && !push && !pull && !review && !lfs && op!="fetch")throw std::runtime_error("未知 Git 操作");
        if(p.contains("sshRepo"))throw std::runtime_error("请切换到 GitHub OAuth 或 Token 账号");
        if(op=="fetchParentBase" && !q.contains("parent"))throw std::runtime_error("请选择直接上游");
        if(!review && q.contains("parent"))throw std::runtime_error("此操作不能指定上游");
        auto name=githubRepository(q.at("repo").get<std::string>());
        GitHttp http{p,caFile,progress,"https://github.com/"+name+".git"};
        http.check(0,"");
        Handle<git_repository,git_repository_free> repo;
        std::string localRef;
        auto checkTagCheckout=[&] {
#ifdef _WIN32
            if(q.contains("tagCheckout") && (!tag || !q.at("tagCheckout").is_object() ||
               checkoutReference(folder)!=q.at("tagCheckout")))
                throw std::runtime_error("标签所在工作树已变化，请重新打开仓库");
#endif
        };
        auto checkScheduled=[&](git_repository* current) {
#ifdef _WIN32
            if(!q.contains("scheduledCheckout"))return;
            auto& expected=q.at("scheduledCheckout");
            if(op!="fetch" || !expected.is_object() || checkoutReference(folder)!=expected ||
               git_repository_state(current)!=GIT_REPOSITORY_STATE_NONE || git_repository_head_detached(current)!=0)
                throw std::runtime_error("自动抓取已停止，请重新核对工作树和仓库状态");
#else
            (void)current;
#endif
        };
        if(!clone) {
            check(git_repository_open_ext(repo.out(),folder.c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
            if(publish && !noOrigin(repo))throw std::runtime_error("已有 origin 配置或跟踪引用，无法发布新仓库");
            if(op=="fetch")fetchIssue="configuration";
            if(!publish && originName(repo,push)!=name)throw std::runtime_error("origin 已变化，请刷新并核对仓库");
            if(op=="fetch")fetchIssue="workspace";
            auto& version=q.at("version");
            checkScheduled(repo);
#ifdef _WIN32
            if(q.contains("commitCheckout") && (op!="push" || !q.at("commitCheckout").is_object() ||
               checkoutReference(folder)!=q.at("commitCheckout")))
                throw std::runtime_error("提交后的工作树已变化，请手动核对并推送");
#endif
            verify(folder,version,pull);
            fetchIssue=nullptr;
#ifdef _WIN32
            if(lfs)return fetchLfs(repo,http,q);
#endif
            if(review && q.contains("parent")) {
                if(!q.value("confirmed",false) || q.value("confirmedId","")!=p.value("id",""))
                    throw std::runtime_error("请重新确认检出账号");
                http.url="https://github.com/"+verifiedContributionRepo(q,http)+".git";
            }
            http.head=version.at("head").get<std::string>();
            auto branch=version.at("branch").get<std::string>();
            localRef=http.ref="refs/heads/"+branch;
            if(op=="push" || pull) {
                auto destination=originBranch(repo,branch);
                if(destination.empty() || destination!=q.value("originBranch",branch))
                    throw std::runtime_error("请刷新并核对 origin 跟踪分支，当前设置已改变或不受支持");
                http.ref="refs/heads/"+destination;
                if(q.value("createOnly",false)) {
                    git_oid tracked{};
                    if(!push || q.contains("reviewedTip") || destination!=branch ||
                       git_reference_name_to_id(&tracked,repo,("refs/remotes/origin/"+destination).c_str())!=GIT_ENOTFOUND)
                        throw std::runtime_error("远程分支信息已变化，请先抓取再核对");
                    http.firstPush=true;
                }
                if(q.contains("reviewedTip")) {
                    Ref tracked;
                    check(git_reference_lookup(tracked.out(),repo,("refs/remotes/origin/"+destination).c_str()),
                          "本地跟踪引用已移除，请先抓取再预览");
                    auto tip=git_reference_target(tracked);
                    if(!tip || q.at("reviewedTip")!=oid(tip))
                        throw std::runtime_error("跟踪分支在预览后已变化，请重新预览");
                }
            }
            if((push || pull) && (http.head.empty() || git_repository_head_detached(repo)!=0 ||
               git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE))
                throw std::runtime_error("请在正常分支上完成首次提交或处理未完成的 Git 操作");
        }
        if(push) {
            if(tag) {
                if(!q.value("confirmed",false))throw std::runtime_error("请确认要发布的本地标签");
                checkTagCheckout();verifyTag(repo,q);
                http.ref="refs/tags/"+q.at("name").get<std::string>();
                http.head=q.at("target").get<std::string>();
            }
            if(p.value("id","").empty() || p.value("id","")!=q.value("confirmedId",""))
                throw std::runtime_error("推送前请核对账号");
            auto identity=execute(p,{{"op","check"}},caFile);
            if(!identity.value("ok",false))return identity;
            if(publish) {
                auto login=identity.at("login").get<std::string>(),owner=name.substr(0,name.find('/'));
                bool personal=q.at("personal").get<bool>(),privateRepo=q.at("private").get<bool>();
                auto ownerId=q.at("ownerId").get<std::string>(),description=q.value("description","");
                if(!q.value("confirmed",false) || q.at("repo")!=name || name.ends_with(".git") ||
                   p.value("login","")!=login || ownerId.empty() || ownerId.find_first_not_of("0123456789")!=ownerId.npos ||
                   (personal?(owner!=login || ownerId!=p.value("id","")):(owner==login || ownerId==p.value("id",""))))
                    throw std::runtime_error("请重新确认发布账号、所有者和仓库名称");
                // A previously selected organization may have been renamed, or
                // the account may no longer see it. Resolve the numeric ID again
                // before issuing any write under that organization name.
                if(!personal) {
                    http.check(0,"");
                    auto owners=execute(p,{{"op","publishOwners"}},caFile);
                    if(!owners.value("ok",false))return owners;
                    bool matches=false;
                    for(const auto& org:owners.at("orgs"))
                        if(org.at("login")==owner && org.at("id")==ownerId){matches=true;break;}
                    if(!matches)throw std::runtime_error("组织身份或访问权限已变化，请重新选择");
                }
                auto preflight=[&]{
                    http.check(0,"");
                    verify(folder,q.at("version"),false,true);
                    if(!noOrigin(repo) || git_repository_head_detached(repo)!=0 ||
                       git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)
                        throw std::runtime_error("仓库状态或 origin 配置已变化");
                };
                preflight();
                target=name;stage="creating";
                createEmptyRepository(p,name,description,personal,privateRepo,ownerId,caFile);
                stage="created";
                preflight();
                Handle<git_remote,git_remote_free> created;
                git_remote_create_options create=GIT_REMOTE_CREATE_OPTIONS_INIT;
                create.repository=repo;create.name="origin";create.flags=GIT_REMOTE_CREATE_SKIP_INSTEADOF;
                check(git_remote_create_with_opts(created.out(),http.url.c_str(),&create),"无法添加 origin");
                if(originName(repo,true)!=name)throw std::runtime_error("origin 地址不匹配");
                stage="linked";http.firstPush=true;
                http.check(0,"");
            }
        }
        git_fetch_options fetch=GIT_FETCH_OPTIONS_INIT;
        fetch.callbacks=http.callbacks();
        if(clone) {
            if(folder.empty() || folder.find('\0')!=folder.npos)throw std::runtime_error("请选择克隆目录");
            auto target=std::filesystem::absolute(std::filesystem::u8path(folder));
            git_clone_options opts=GIT_CLONE_OPTIONS_INIT;
            opts.fetch_opts=fetch;
            opts.local=GIT_CLONE_NO_LOCAL;
            opts.checkout_opts.progress_payload=&progress;
            opts.checkout_opts.progress_cb=[](const char*,size_t done,size_t total,void* data) {
                auto& transfer=*static_cast<Transfer*>(data);
                transfer.files=total;transfer.checkedOut=done;
            };
            opts.remote_cb=[](git_remote** out,git_repository* r,const char* key,const char* url,void*){
                git_remote_create_options create=GIT_REMOTE_CREATE_OPTIONS_INIT;
                create.repository=r;create.name=key;create.flags=GIT_REMOTE_CREATE_SKIP_INSTEADOF;
                return git_remote_create_with_opts(out,url,&create);
            };
            installRepository(target,[&](const std::string& temporary) {
                Handle<git_repository,git_repository_free> checkout;
                http.check(git_clone(checkout.out(),http.url.c_str(),temporary.c_str(),&opts),
                           "克隆失败，请检查目标路径、磁盘空间和仓库权限");
                http.check(0,"");
            });
        } else {
            Handle<git_remote,git_remote_free> server;
            git_remote_create_options opts=GIT_REMOTE_CREATE_OPTIONS_INIT;
            opts.repository=repo;opts.flags=GIT_REMOTE_CREATE_SKIP_INSTEADOF;
            if(!review)opts.fetchspec="+refs/heads/*:refs/remotes/origin/*";
            check(git_remote_create_with_opts(server.out(),http.url.c_str(),&opts));
            if(review)return fetchContribution(repo,server,fetch,http,folder,q);
            if(push) {
                http.beforePush=[&](const git_oid& oldTip) {
                    if(op=="push" && q.contains("reviewedTip") && q.at("reviewedTip")!=oid(&oldTip))
                        throw std::runtime_error("远程提交在预览后已变化，请先抓取再重新预览");
                    if(!tag && localRef!=http.ref && git_oid_is_zero(&oldTip))
                        throw std::runtime_error("远程跟踪的分支已不存在，未创建新分支");
                    auto recheck=[&] {
                        verify(folder,q.at("version"),false);
                        if(op=="push"){verifyDestination(folder,q,true);return;}
                        Handle<git_repository,git_repository_free> fresh;
                        check(git_repository_open_ext(fresh.out(),folder.c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
                        if(originName(fresh,true)!=name || git_repository_state(fresh)!=GIT_REPOSITORY_STATE_NONE)
                            throw std::runtime_error("仓库状态或推送地址已变化，请重新核对");
                        if(tag){checkTagCheckout();verifyTag(fresh,q);}
                    };
                    recheck();
#ifdef _WIN32
                    uploadLfs(repo,server,http,oldTip,tag?q.value("sha",""):http.head,recheck);
#endif
                };
                git_push_options options=GIT_PUSH_OPTIONS_INIT;
                options.callbacks=http.callbacks();
                auto spec=(tag?http.ref:localRef)+":"+http.ref;
                char* raw=spec.data();git_strarray specs{&raw,1};
                http.check(git_remote_push(server,&specs,&options),tag?"未确认标签发布，请核对远程同名标签和权限":"推送未确认，请抓取并核对远程分支");
                if(tag) {
                    if(!http.accepted)throw std::runtime_error("未收到新建标签确认，请核对远程同名标签");
                    return {{"ok",true}};
                }
                if(!http.accepted)throw std::runtime_error("未收到远程确认，请抓取并核对分支");
                // Publish new branches without changing any existing upstream configuration.
                if(localRef!=http.ref)return {{"ok",true}};
                auto branch=localRef.substr(11);
                Handle<git_config,git_config_free> config;
                const char* existing=nullptr;
                if(!git_repository_config_snapshot(config.out(),repo) &&
                   git_config_get_string(&existing,config,("branch."+branch+".remote").c_str())==GIT_ENOTFOUND &&
                   git_config_get_string(&existing,config,("branch."+branch+".merge").c_str())==GIT_ENOTFOUND) {
                    Ref current;
                    if(git_branch_lookup(current.out(),repo,branch.c_str(),GIT_BRANCH_LOCAL)<0 ||
                       git_branch_set_upstream(current,("origin/"+branch).c_str())<0)
                        return {{"ok",true},{"warning","推送已完成，但本地上游设置失败，请检查分支配置"}};
                }
            } else {
                fetch.download_tags=GIT_REMOTE_DOWNLOAD_TAGS_NONE;
                if(pull) {
                    http.check(git_remote_fetch(server,nullptr,&fetch,"fetch origin"),"无法完成抓取，请检查远程仓库");
                    return fastForward(repo,folder,q,http,server);
                }
                auto rc=git_remote_download(server,nullptr,&fetch);
                auto confirmed=rc==0 && q.contains("pendingTags")?
                    confirmedTags(server,q.at("pendingTags")):Json::object();
                git_remote_disconnect(server);
                fetchIssue=http.issue;
                http.check(rc,"无法完成抓取，请检查远程仓库");
                fetchIssue="configuration";
                // A fetch leaves the workspace interactive. Re-open
                // config after the network wait, before changing local refs.
                Handle<git_repository,git_repository_free> fresh;
                check(git_repository_open_ext(fresh.out(),folder.c_str(),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
                if(std::string_view(git_repository_path(repo))!=git_repository_path(fresh) || originName(fresh,false)!=name)
                    throw std::runtime_error("抓取期间 origin 或工作树已变化，未更新跟踪分支");
                checkScheduled(fresh);
                fetchIssue="references";
                auto phase=Transfer::FetchPhase::Download;
                if(progress.cancel || !progress.fetchPhase.compare_exchange_strong(phase,Transfer::FetchPhase::Updating))
                    throw std::runtime_error("抓取已取消");
                check(git_remote_update_tips(server,&fetch.callbacks,fetch.update_fetchhead,fetch.download_tags,"fetch origin"),
                      "更新跟踪分支失败，请刷新后核对本地引用");
                if(!confirmed.empty())return {{"ok",true},{"confirmedTags",std::move(confirmed)}};
            }
        }
        return {{"ok",true}};
    } catch(const Json::exception&) {return failure("仓库、账号或 GitHub 响应无效");}
      catch(const std::filesystem::filesystem_error&) {return {{"ok",false},{"error","无法访问克隆目标目录"}};}
      catch(const std::exception& e){return failure(e.what());}
}
}
