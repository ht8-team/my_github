#pragma once
#include "remote.hpp"
#include <git2.h>
#include <exception>

namespace mygh {
struct GitHttp {
    const Json& profile;
    const std::string& caFile;
    Transfer& progress;
    std::string url,ref,head;
    const char* failure=nullptr;
    const char* issue=nullptr; // Stable category only. Never return response bodies or proxy addresses.
    bool accepted=false,firstPush=false;
    std::function<void(const git_oid&)> beforePush;
    std::exception_ptr rejected;
    git_remote_callbacks callbacks();
    void check(int status,const char* fallback) const;
};
void initializeNetwork();
void createEmptyRepository(const Json& profile,const std::string& name,const std::string& description,
                           bool personal,bool privateRepo,const std::string& ownerId,const std::string& caFile);
std::string pullCacheRef(const Json& request);
std::string originBranch(git_repository* repo,const std::string& localBranch);
Json originState(git_repository* repo,const std::string& branch,const std::string& head);
}
