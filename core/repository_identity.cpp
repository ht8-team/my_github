#include "repository_identity.hpp"
#include "git_handles.hpp"
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace mygh::gitdetail {
namespace {
using Config=Handle<git_config,git_config_free>;
namespace fs=std::filesystem;

// libgit2 1.7 frees the config handle itself when an uncommitted
// transaction is freed. From 1.8 onward it releases only the backend.
// A commit (also a failed commit) always leaves the handle with the caller.
struct ConfigLock {
    Config& config;
    Handle<git_transaction,git_transaction_free> tx;
    bool finished=false;
    explicit ConfigLock(Config& target):config(target) {
        check(git_config_lock(tx.out(),config),"无法锁定仓库配置，请检查权限或稍后重试");
    }
    void commit() {
        int rc=git_transaction_commit(tx);
        finished=true;
        check(rc,"保存失败，请重新核对仓库配置");
    }
    ~ConfigLock() {
        if(finished)return;
        int major=0,minor=0,revision=0;
        git_libgit2_version(&major,&minor,&revision);
        if(major==1 && minor<8)config.ptr=nullptr;
    }
};

bool clean(const std::string& value) {
    return value.size()<=1024 && std::none_of(value.begin(),value.end(),[](unsigned char c){
        return c<32 || c==127 || c=='<' || c=='>';
    }) && value.find("\xe2\x80\xa8")==value.npos && value.find("\xe2\x80\xa9")==value.npos;
}

void validate(const std::string& name,const std::string& email) {
    auto at=email.find('@');
    if(name.empty() || name.front()==' ' || name.back()==' ' || !clean(name) || !clean(email) ||
       !at || at==email.npos || at+1==email.size() || at!=email.rfind('@') || email.find(' ')!=email.npos)
        throw std::runtime_error("请核对提交姓名和邮箱");
    Handle<git_signature,git_signature_free> signature;
    check(git_signature_now(signature.out(),name.c_str(),email.c_str()),"提交身份无效");
    if(name!=signature.ptr->name || email!=signature.ptr->email)
        throw std::runtime_error("请移除姓名和邮箱两端的标点");
}

// Iterate the repository's actual config stack so conditional global includes
// are resolved for this checkout. Only return the two identity fields.
Json inspect(git_repository* repo) {
    Config config;
    check(git_repository_config_snapshot(config.out(),repo),"无法读取 Git 配置");
    int perWorktree=0;
    int rc=git_config_get_bool(&perWorktree,config,"extensions.worktreeconfig");
    if((rc<0 && rc!=GIT_ENOTFOUND) || perWorktree)
        throw std::runtime_error("此仓库启用了工作树专属配置，请用 Git 管理提交身份");
    Json local=Json::object(),defaults=Json::object();
    Handle<git_config_iterator,git_config_iterator_free> it;
    check(git_config_iterator_new(it.out(),config));
    git_config_entry* entry=nullptr;
    while((rc=git_config_next(&entry,it))==0) {
        std::string_view key=entry->name;
        if(key!="user.name" && key!="user.email")continue;
        const char* field=key=="user.name"?"name":"email";
        if(entry->level>GIT_CONFIG_LEVEL_LOCAL ||
           (entry->level==GIT_CONFIG_LEVEL_LOCAL && (entry->include_depth || local.contains(field))))
            throw std::runtime_error("提交身份来自引用文件或有多个值，请用 Git 核对配置");
        std::string value=entry->value?entry->value:"";
        if(!clean(value))throw std::runtime_error("Git 身份过长或含特殊字符，请用 Git 核对配置");
        (entry->level==GIT_CONFIG_LEVEL_LOCAL?local:defaults)[field]=value;
    }
    check(rc==GIT_ITEROVER?0:rc,"无法完整读取 Git 配置");
    Json review={{"local",local},{"defaults",defaults},{"directory",git_repository_commondir(repo)}};
    try {(void)review.dump();}catch(const Json::exception&){throw std::runtime_error("Git 配置不是有效的 UTF-8 文本");}
    return review;
}
}

Json repositoryIdentity(git_repository* repo,const Json& q) {
    auto directory=git_repository_commondir(repo);
    if(!directory)throw std::runtime_error("无法定位仓库配置");
    std::error_code error;
    auto file=fs::u8path(directory)/"config";
    if(fs::symlink_status(file,error).type()!=fs::file_type::regular || fs::hard_link_count(file,error)!=1)
        throw std::runtime_error("请用 Git 管理链接或非普通配置文件");
    auto review=inspect(repo);
    if(q.at("op")=="repositoryIdentity")return {{"review",review}};
    if(!q.value("confirmed",false))throw std::runtime_error("请先确认身份变更");
    bool custom=q.at("custom").get<bool>();
    if(custom)validate(q.value("name",""),q.value("email",""));
    Config stack,local;
    check(git_repository_config(stack.out(),repo));
    check(git_config_open_level(local.out(),stack,GIT_CONFIG_LEVEL_LOCAL),"无法打开本仓库配置");
    ConfigLock transaction(local);
    // A new repository handle bypasses any cached config from before the lock.
    Handle<git_repository,git_repository_free> fresh;
    check(git_repository_open_ext(fresh.out(),git_repository_workdir(repo),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr));
    if(review!=q.at("review") || inspect(fresh)!=review)
        throw std::runtime_error("Git 身份已变化，请重新打开仓库设置");
    for(auto field:{"name","email"}) {
        auto key=std::string("user.")+field;
        if(custom)check(git_config_set_string(local,key.c_str(),q.at(field).get_ref<const std::string&>().c_str()),"无法写入仓库身份");
        else if(review.at("local").contains(field))check(git_config_delete_entry(local,key.c_str()),"无法清除仓库身份");
    }
    transaction.commit();
    Handle<git_repository,git_repository_free> updated;
    check(git_repository_open_ext(updated.out(),git_repository_workdir(repo),GIT_REPOSITORY_OPEN_NO_SEARCH,nullptr),
          "配置已写入，请刷新仓库并核对身份");
    Handle<git_signature,git_signature_free> identity;
    Json result={{"saved",true}};
    if(git_signature_default(identity.out(),updated)==0) {
        result["author"]=identity.ptr->name;
        result["email"]=identity.ptr->email;
    }
    return result;
}
}
