#pragma once
#include "git_handles.hpp"
#include "github.hpp"

namespace mygh::gitdetail {
Json changeWorktreeRegistration(git_repository* repo,const Json& request);
Json renameWorktree(git_repository* repo,const Json& request);
Json addWorktree(git_repository* repo,const Json& request);
Json worktreeList(git_repository* repo);
Json branchWorktree(git_repository* repo,const std::string& name,const std::string& expectedTip);
void checkWorktree(git_repository* repo,const Json& expected);
}
