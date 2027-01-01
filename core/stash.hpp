#pragma once
#include "local.hpp"
#include <git2.h>

namespace mygh::gitdetail {
Json branchStashes(git_repository* repo,const std::string& branch);
std::string stashAll(git_repository* repo,const std::string& branch);
Json stashCatalog(git_repository* repo,const std::string& branch,const Json& request);
Json stashPreview(git_repository* repo,const std::string& branch,const Json& request,ImageDiff* images,DiffContext* context);
Json consumeStash(git_repository* repo,const std::string& branch,const Json& request,bool restore);
}
