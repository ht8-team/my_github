#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
Json localTags(git_repository* repo);
Json tagDetails(git_repository* repo,const Json& q);
Json changeTag(git_repository* repo,git_commit* tip,const Json& version,const Json& q);
void verifyTag(git_repository* repo,const Json& q);
}
