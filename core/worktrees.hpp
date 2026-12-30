#pragma once
#include "git_handles.hpp"
#include "github.hpp"

namespace mygh::gitdetail {
Json changeWorktreeRegistration(git_repository* repo,const Json& request);
#ifdef _WIN32
Json checkoutReference(const std::string& folder);
#endif
Json renameWorktree(git_repository* repo,const Json& request);
Json addWorktree(git_repository* repo,const Json& request);
Json worktreeList(git_repository* repo);
void checkBranchEdit(git_repository* repo,const std::string& source,const std::string& destination={});
Json branchWorktree(git_repository* repo,const std::string& name,const std::string& expectedTip);
void checkWorktree(git_repository* repo,const Json& expected);

inline bool gitlink(const git_diff_delta* d) {
    return d && (d->old_file.mode==GIT_FILEMODE_COMMIT || d->new_file.mode==GIT_FILEMODE_COMMIT);
}
Json moduleDiff(git_repository* repo,const git_diff_delta* delta,bool working);
std::string moduleText(const Json& module);
void stageModule(git_repository* repo,git_index* index,const git_diff_delta* delta,const Json& selection);
}
