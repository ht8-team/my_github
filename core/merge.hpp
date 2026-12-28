#pragma once
#include "github.hpp"
#include "git_handles.hpp"
#include <git2.h>

namespace mygh::gitdetail {
bool isolateMergeWrites(git_repository* repo);
Json handleConflicts(git_repository* repo,git_index* index,const Json& q,bool apply);
void validateCommit(Handle<git_signature,git_signature_free>& signature,git_repository* repo,const Json& request,bool preserveMessages=false);
// For read-only requests with their own repository handle. Installs a temporary
// object backend that lives until the request releases the repository.
std::string mergeability(git_repository* repo,git_commit* base,git_commit* head);
Json branchMerge(git_repository* repo,git_commit* tip,const Json& version,const Json& request);
}
