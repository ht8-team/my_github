#pragma once
#include "github.hpp"
#include <vector>

namespace mygh {
// UTF-8 worktree paths. No network, Git executable or account credentials.
struct ImageDiff {
    std::vector<unsigned char> before,after;
    bool oversized=false;
};
Json local(const std::string& folder,const Json& request,ImageDiff* images=nullptr);
std::string historyUrl(const std::string& repository,const Json& row,const std::string& gitPath={});
bool validTagName(const std::string& name);
bool validBranchName(const std::string& name);
}
