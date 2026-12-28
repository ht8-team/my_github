#pragma once
#include "github.hpp"

namespace mygh {
// UTF-8 worktree paths. No network, Git executable or account credentials.
Json local(const std::string& folder, const Json& request);
bool validTagName(const std::string& name);
bool validBranchName(const std::string& name);
}
