#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
// For read-only requests with their own repository handle. Installs a temporary
// object backend that lives until the request releases the repository.
std::string mergeability(git_repository* repo,git_commit* base,git_commit* head);
Json branchMerge(git_repository* repo,git_commit* tip,const Json& version,const Json& request);
}
