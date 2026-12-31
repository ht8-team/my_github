#pragma once
#include "local.hpp"
#include <git2.h>

namespace mygh {
Json nameFirstBranch(git_repository*,const std::string& folder,const Json& version,const Json& request);
Json branchFromBase(git_repository*,const std::string& folder,git_commit* head,const Json& version,
                    const Json& request,size_t changes,const CheckoutProgress* progress);
}
