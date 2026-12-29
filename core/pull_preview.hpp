#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
// Compare committed trees only. Callers supply a verified repository and the
// captured local HEAD. Sync previews compare either side of its configured
// tracking branch. Subsequent file selections pin the initial remote tip.
Json pullRange(git_repository* repo,git_commit* head,const Json& version,const Json& q);
}
