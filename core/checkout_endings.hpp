#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
// Optional, read-only metadata. Call only for uncommitted worktree changes.
Json checkoutEndings(git_repository* repo,const git_diff_delta* delta);
}
