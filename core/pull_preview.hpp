#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
// Compare committed trees only. Callers supply a verified repository and the
// captured local HEAD; a subsequent selection must pin the initial base tip.
Json pullRange(git_repository* repo,git_commit* head,const Json& version,const Json& q);
}
