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
    bool accepted=false,firstPush=false;
    git_remote_callbacks callbacks();
    void check(int status,const char* fallback) const;
};
void initializeNetwork();
void createEmptyRepository(const Json& profile,const std::string& name,const std::string& description,
                           bool personal,bool privateRepo,const std::string& ownerId,const std::string& caFile);
std::string pullCacheRef(const std::string& number);
Json originState(git_repository* repo,const std::string& branch,const std::string& head);
}
