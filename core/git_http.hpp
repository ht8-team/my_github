#pragma once
#include "remote.hpp"
#include <git2.h>

namespace mygh {
struct GitHttp {
    const Json& profile;
    const std::string& caFile;
    Transfer& progress;
    std::string url,ref,head;
    const char* failure=nullptr;
    bool accepted=false;
    git_remote_callbacks callbacks();
    void check(int status,const char* fallback) const;
};
void initializeNetwork();
std::string pullCacheRef(const std::string& number);
Json originState(git_repository* repo,const std::string& branch,const std::string& head);
}
