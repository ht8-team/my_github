#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
Json branchMerge(git_repository* repo,git_commit* tip,const Json& version,const Json& request);
}
