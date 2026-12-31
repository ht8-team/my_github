#pragma once
#include "local.hpp"
#include "signing.hpp"
#include <git2.h>
#include <vector>

namespace mygh::gitdetail {
void readAttribution(Json& row,const git_commit* commit,bool github);
void markOriginCommits(git_repository* repo,Json& rows);
Json rangeCommits(git_repository* repo,const Json& ids);
void historyRange(git_repository* repo,git_commit* newest,git_tree** base,const Json& request,Json& metadata);
Json undoCandidate(git_repository* repo,git_commit* tip,git_index* index);
Json rewriteHistory(git_repository* repo,git_commit* tip,const Json& version,const Json& request);
void checkRewriteCommit(git_commit* item);
void checkRewriteRange(git_repository* repo,const std::vector<git_oid>& newestFirst);
Json resetCommit(git_repository* repo,git_commit* tip,git_index* index,const Json& version,const Json& request);
Json undoCommit(git_repository* repo,git_commit* tip,git_index* index,const Json& version,const Json& request);
void commitWithLock(git_oid& updated,git_repository* repo,git_commit* tip,git_tree* tree,
    git_signature* committer,const Json& version,const Json& request,const CommitSigner* signer);
Json replayCommit(git_repository* repo,git_commit* tip,const Json& version,const Json& request,const CheckoutProgress* progress);
}
