#pragma once
#include "git_handles.hpp"
#include "github.hpp"

namespace mygh::gitdetail {
Json addWorktree(git_repository* repo,const Json& request);
Json worktreeList(git_repository* repo);
void checkWorktree(git_repository* repo,const Json& expected);
}
