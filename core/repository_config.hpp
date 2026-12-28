#pragma once
#include "git_handles.hpp"
#include <filesystem>

namespace mygh::gitdetail {
using Config=Handle<git_config,git_config_free>;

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

inline void checkRepositoryConfig(git_repository* repo) {
    namespace fs=std::filesystem;
    auto directory=git_repository_commondir(repo);
    if(!directory)throw std::runtime_error("无法定位仓库配置");
    std::error_code error;
    auto file=fs::u8path(directory)/"config";
    if(fs::symlink_status(file,error).type()!=fs::file_type::regular || fs::hard_link_count(file,error)!=1)
        throw std::runtime_error("请用 Git 管理链接或非普通配置文件");
}
}
