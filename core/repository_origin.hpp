#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
Json repositoryOrigin(git_repository* repo,const Json& request);
}
