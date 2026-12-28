#include "repository_origin.hpp"
#include "repository_config.hpp"
#include <map>
#include <string_view>

namespace mygh::gitdetail {
namespace {
constexpr std::string_view tracking="refs/remotes/origin/",pulls="refs/mygithub/pulls/",parents="refs/mygithub/parents/";
constexpr auto mapping="+refs/heads/*:refs/remotes/origin/*";
constexpr auto changed="远程配置或跟踪引用已变化，请重新打开仓库设置";
constexpr auto complexConfig="此 origin 使用了特殊配置，请用 Git 核对远程仓库";
struct Tip {
    git_oid id{};
    std::string symbolic;
};
using Tips=std::map<std::string,Tip>;
using Repo=Handle<git_repository,git_repository_free>;

std::string canonical(const std::string& input) {
    auto name=githubRepository(input);
    if(githubRepository(name)!=name)throw std::runtime_error("请核对仓库名称的 .git 后缀");
    return "https://github.com/"+name+".git";
}

// Only a single, directly configured GitHub HTTPS origin can be edited.
// Never include the original input or an arbitrary config value in errors.
std::string readUrl(git_repository* repo) {
    checkRepositoryConfig(repo);
    Config config;
    check(git_repository_config_snapshot(config.out(),repo));
    int worktree=0;
    int rc=git_config_get_bool(&worktree,config,"extensions.worktreeconfig");
    if((rc<0 && rc!=GIT_ENOTFOUND) || worktree)throw std::runtime_error(complexConfig);
    Handle<git_config_iterator,git_config_iterator_free> it;
    check(git_config_iterator_new(it.out(),config));
    git_config_entry* entry=nullptr;
    std::string url;
    bool fetch=false;
    while((rc=git_config_next(&entry,it))==0) {
        std::string_view key=entry->name;
        if(key.starts_with("url.") && (key.ends_with(".insteadof") || key.ends_with(".pushinsteadof"))
           && (!entry->value || std::string_view(entry->value).starts_with("https://github.com/") ||
              std::string_view("https://github.com/").starts_with(entry->value)))
            throw std::runtime_error(complexConfig);
        if(!key.starts_with("remote.origin."))continue;
        if(entry->level!=GIT_CONFIG_LEVEL_LOCAL || entry->include_depth || !entry->value)
            throw std::runtime_error(complexConfig);
        if(key=="remote.origin.url" && url.empty()) {
            url=entry->value;
            if(!url.starts_with("https://github.com/"))throw std::runtime_error(complexConfig);
            try {(void)canonical(url);}catch(const std::runtime_error&){throw std::runtime_error(complexConfig);}
        } else if(key=="remote.origin.fetch" && !fetch && std::string_view(entry->value)==mapping)fetch=true;
        else throw std::runtime_error(complexConfig);
    }
    check(rc==GIT_ITEROVER?0:rc);
    if(fetch==url.empty())throw std::runtime_error(complexConfig);
    return url;
}

Tips collect(git_repository* repo) {
    Tips tips;
    Handle<git_reference_iterator,git_reference_iterator_free> it;
    check(git_reference_iterator_new(it.out(),repo));
    for(;;) {
        Ref ref;
        auto rc=git_reference_next(ref.out(),it);
        if(rc==GIT_ITEROVER)break;
        check(rc);
        std::string name=git_reference_name(ref);
        if(!name.starts_with(tracking) && !name.starts_with(pulls) && !name.starts_with(parents))continue;
        auto& tip=tips[name];
        if(auto id=git_reference_target(ref))tip.id=*id;
        else {
            auto target=git_reference_symbolic_target(ref);
            if(!target || name!="refs/remotes/origin/HEAD" || !std::string_view(target).starts_with(tracking))
                throw std::runtime_error(complexConfig);
            tip.symbolic=target;
        }
    }
    return tips;
}

Json inspect(git_repository* repo,Tips& tips) {
    if(git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)
        throw std::runtime_error("请先完成未结束的 Git 操作");
    auto url=readUrl(repo);
    tips=collect(repo);
    std::string manifest=url+"\n";
    for(const auto& [name,tip]:tips)
        manifest+=name+" "+(tip.symbolic.empty()?oid(&tip.id):tip.symbolic)+"\n";
    git_oid digest{};
    check(git_odb_hash(&digest,manifest.data(),manifest.size(),GIT_OBJECT_BLOB));
    return {{"directory",git_repository_commondir(repo)},{"url",url},{"count",tips.size()},{"digest",oid(&digest)}};
}

std::string archived(const std::string& root,const std::string& name) {
    if(name.starts_with(parents))return root+"parents/"+name.substr(parents.size());
    return name.starts_with(tracking)?root+"heads/"+name.substr(tracking.size()):root+"pulls/"+name.substr(pulls.size());
}

// Never force a write. A previous partial attempt may have created the same tip.
bool preserve(git_repository* repo,const std::string& name,const Tip& tip,const std::string& root) {
    auto path=root.empty()?name:archived(root,name);
    auto target=tip.symbolic;
    if(!target.empty() && !root.empty())target=archived(root,target);
    Ref created;
    int rc=target.empty()?git_reference_create(created.out(),repo,path.c_str(),&tip.id,0,nullptr):
        git_reference_symbolic_create(created.out(),repo,path.c_str(),target.c_str(),0,nullptr);
    if(!rc)return true;
    Ref old;
    if(git_reference_lookup(old.out(),repo,path.c_str())<0)return false;
    if(auto id=git_reference_target(old))return target.empty() && git_oid_equal(id,&tip.id);
    return !target.empty() && target==git_reference_symbolic_target(old);
}

void reopen(Repo& fresh,git_repository* repo) {
    check(git_repository_open_ext(fresh.out(),git_repository_workdir(repo),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
}
}

Json repositoryOrigin(git_repository* repo,const Json& q) {
    Tips tips;
    auto review=inspect(repo,tips);
    if(q.at("op")=="repositoryOrigin")return {{"review",review}};
    if(!q.value("confirmed",false))throw std::runtime_error("请确认远程仓库地址");
    auto url=canonical(q.at("url").get<std::string>());
    if(review!=q.at("review"))throw std::runtime_error(changed);
    auto previous=review.at("url").get<std::string>();
    if(!previous.empty() && canonical(previous)==url)throw std::runtime_error("远程仓库没有变化");
    Config stack,local;
    check(git_repository_config(stack.out(),repo));
    check(git_config_open_level(local.out(),stack,GIT_CONFIG_LEVEL_LOCAL));
    ConfigLock config(local);
    Handle<git_transaction,git_transaction_free> refs;
    check(git_transaction_new(refs.out(),repo));
    for(const auto& [name,tip]:tips) {
        check(git_transaction_lock_ref(refs,name.c_str()),"跟踪引用正在使用，请稍后重试");
        check(git_transaction_remove(refs,name.c_str()));
    }
    Repo current;
    reopen(current,repo);
    Tips locked;
    if(inspect(current,locked)!=review)throw std::runtime_error(changed);
    check(git_config_set_string(local,"remote.origin.url",url.c_str()),"无法写入远程地址");
    if(previous.empty())check(git_config_set_string(local,"remote.origin.fetch",mapping),"无法写入抓取规则");
    auto root="refs/mygithub/origins/"+review.at("digest").get<std::string>()+"/";
    for(const auto& [name,tip]:locked)
        if(!preserve(repo,name,tip,root))throw std::runtime_error("无法备份旧引用，未切换远程仓库");
    // Ref updates and config commits are separate on disk. Restore only
    // missing tips while the old URL is still active, never overwrite a race.
    try {
        check(git_transaction_commit(refs));
        Repo finalCheck;
        reopen(finalCheck,repo);
        if(!collect(finalCheck).empty() || readUrl(finalCheck)!=previous)throw std::runtime_error(changed);
        config.commit();
    } catch(...) {
        Repo recovery;
        reopen(recovery,repo);
        if(readUrl(recovery)==previous) {
            bool restored=true;
            for(const auto& [name,tip]:locked)if(!preserve(recovery,name,tip,{}))restored=false;
            if(restored)throw std::runtime_error("未切换远程仓库，已保留原引用。请刷新后重试");
        }
        throw std::runtime_error("远程更新未完成，请用 Git 检查 origin 和 refs/mygithub/origins 下的备份");
    }
    return {{"repo",githubRepository(url)},{"archived",tips.size()}};
}
}
