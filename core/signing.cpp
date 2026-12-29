#include "signing.hpp"
#include "git_handles.hpp"
#include <memory>
#include <vector>

namespace mygh::gitdetail {
namespace {
Json blocked(const char* error){return {{"required",true},{"error",error}};}
Json readPolicy(git_config* config) {
    int enabled=0;
    auto rc=git_config_get_bool(&enabled,config,"commit.gpgsign");
    if(rc==GIT_ENOTFOUND || (!rc && !enabled))return Json::object();
    if(rc)return blocked("commit.gpgsign 无效，请检查 Git 配置。");
    const char* value=nullptr;
    if(git_config_get_string(&value,config,"gpg.format") || !value || std::string_view(value)!="ssh")
        return blocked("仓库要求其他格式的签名，请使用对应的 Git 签名工具。");
    if(git_config_get_string(&value,config,"gpg.ssh.program")!=GIT_ENOTFOUND)
        return blocked("仓库指定了外部 SSH 签名程序，请使用对应的 Git 工具。");
    rc=git_config_get_string(&value,config,"user.signingkey");
    if(rc==GIT_ENOTFOUND) {
        if(git_config_get_string(&value,config,"gpg.ssh.defaultkeycommand")!=GIT_ENOTFOUND)
            return blocked("仓库指定了动态签名密钥，请使用对应的 Git 工具。");
        return {{"required",true}};
    }
    // Do not run commands, resolve paths, or include arbitrary config data in a response.
    std::string_view key=(!rc && value)?value:"";
    if(key.starts_with("key::"))key.remove_prefix(5);
    if(key.starts_with("ssh-ed25519 ")) {
        key=key.substr(0,key.find_first_of(" \t",12));
        auto data=key.substr(12);
        if(data.size()==68 && data.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/")==data.npos)
            return {{"required",true},{"expected",std::string(key)}};
    }
    return blocked("仓库指定了其他签名密钥，请使用对应的 Git 工具。");
}
}
// A sibling staging repository cannot resolve includes scoped to the final
// gitdir. Defer the commit until it can be evaluated at its installed path.
Json initialSigningPolicy(git_config* snapshot) {
    if(!snapshot)return blocked("无法读取 Git 设置，请检查配置。");
    Handle<git_config_iterator,git_config_iterator_free> it;
    if(git_config_iterator_new(it.out(),snapshot)<0)return blocked("无法检查 Git 条件配置。");
    git_config_entry* entry=nullptr;
    int rc;
    while(!(rc=git_config_next(&entry,it))) {
        std::string_view name=entry->name;
        if((name.starts_with("includeif.gitdir:") || name.starts_with("includeif.gitdir/i:")) && name.ends_with(".path"))
            return blocked("Git 配置按目录生效，请创建后在变更页提交。");
    }
    if(rc!=GIT_ITEROVER)return blocked("无法检查 Git 条件配置。");
    return readPolicy(snapshot);
}
Json signingPolicy(git_repository* repo) {
    Handle<git_config,git_config_free> config;
    if(git_repository_config_snapshot(config.out(),repo)<0)
        return blocked("无法读取仓库签名设置，请检查 Git 配置。");
    return readPolicy(config);
}
void checkSigning(git_repository* repo,const Json& q,const CommitSigner* signer) {
    Handle<git_config,git_config_free> config;
    check(git_repository_config_snapshot(config.out(),repo),"无法读取 Git 签名配置");
    auto policy=q.value("op","")=="newRepository"?initialSigningPolicy(config):readPolicy(config);
    auto key=q.value("signingKey","");
    if(policy.contains("error"))throw std::runtime_error(policy.value("error",""));
    if(key.empty()) {
        if(signer || policy.value("required",false))throw std::runtime_error("请在选项的 Git 页设置 SSH 提交签名");
        return;
    }
    if(!signer || !signer->sign || !q.value("confirmed",false) || signer->publicKey!=key ||
       policy.value("expected",key)!=key)
        throw std::runtime_error("签名密钥与仓库要求或确认信息不符，请重新核对");
}
void signedObject(git_oid& id,git_repository* repo,git_commit* tip,git_tree* tree,
                  git_signature* committer,const Json& q,const CommitSigner& signer) {
    bool amend=q.at("op")=="amend";
    std::vector<const git_commit*> parents;
    std::vector<std::unique_ptr<git_commit,decltype(&git_commit_free)>> retained;
    if(amend) {
        for(unsigned i=0;i<git_commit_parentcount(tip);++i) {
            git_commit* parent=nullptr;
            check(git_commit_parent(&parent,tip,i),"无法读取原提交的父提交");
            std::unique_ptr<git_commit,decltype(&git_commit_free)> keep(parent,git_commit_free);
            retained.push_back(std::move(keep));
            parents.push_back(parent);
        }
    } else if(tip)parents.push_back(tip);
    git_buf buffer=GIT_BUF_INIT;
    struct Cleanup {git_buf* buf;~Cleanup(){git_buf_dispose(buf);}} cleanup{&buffer};
    check(git_commit_create_buffer(&buffer,repo,amend?git_commit_author(tip):committer,committer,nullptr,
        q.at("message").get_ref<const std::string&>().c_str(),tree,parents.size(),parents.empty()?nullptr:parents.data()),
        "无法生成待签名的提交");
    auto armor=signer.sign({buffer.ptr,buffer.size});
    if(!armor.starts_with("-----BEGIN SSH SIGNATURE-----\n") || !armor.ends_with("\n-----END SSH SIGNATURE-----") ||
        armor.find('\0')!=armor.npos)throw std::runtime_error("SSH 签名失败");
    check(git_commit_create_with_signature(&id,repo,buffer.ptr,armor.c_str(),nullptr),"无法写入签名提交");
}
}
