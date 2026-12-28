#pragma once
#include <git2.h>
#include "local.hpp"

namespace mygh::gitdetail {
// Input is always the selected libgit2 delta, never a user supplied path.
bool readImageDiff(ImageDiff* output,git_repository* repo,const git_diff_delta* delta,bool worktree);
}
