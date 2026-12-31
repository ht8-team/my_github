#pragma once
#include "local.hpp"
#include "git_handles.hpp"
#include <git2.h>
#include <functional>

namespace mygh::gitdetail {
#ifdef _WIN32
Json pendingMerge(git_repository*,git_index*,const Json& version,Json& rows);
Json continueMerge(git_repository*,git_index*,git_commit*,const Json& version,const Json& request);
#endif
bool isolateMergeWrites(git_repository* repo);
Json handleConflicts(git_repository* repo,git_index* index,const Json& q,bool apply);
void validateCommit(Handle<git_signature,git_signature_free>& signature,git_repository* repo,const Json& request,bool preserveMessages=false);
// For read-only requests with their own repository handle. Installs a temporary
// object backend that lives until the request releases the repository.
std::string mergeability(git_repository* repo,git_commit* base,git_commit* head);
Json replaySeries(git_repository* repo,const Json& request,const git_oid* before,git_oid& created);
Json undoPick(git_repository* repo,const Json& version,const Json& request,const CheckoutProgress* progress);
void installWorktree(Json& result,git_repository* repo,const Json& request,const std::string& ref,const git_oid* updated,
    const char* log,git_reference* source,const std::function<void(git_transaction*)>& prepare={});
Json branchRebase(git_repository* repo,git_commit* tip,const Json& version,const Json& request);
Json branchMerge(git_repository* repo,git_commit* tip,const Json& version,const Json& request);
}
