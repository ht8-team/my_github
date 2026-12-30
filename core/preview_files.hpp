#pragma once
#include "local.hpp"
#include <git2.h>

namespace mygh::gitdetail {
const char* changeKind(git_delta_t status);
// Only for read-only comparisons. Index and worktree operations must keep
// their independent add/delete rows and original patch identities.
int previewTreeDiff(git_diff** out,git_repository* repo,git_tree* before,git_tree* after,const git_diff_options& options);
inline constexpr size_t textDiffLimit=2*1024*1024;
std::string binaryPreview(Json& out,git_repository* repo,const git_diff_delta* delta,bool worktree=false);
Json previewFile(const git_diff_delta* delta);
std::string unchangedFileNote(const git_diff_delta* delta);
}
