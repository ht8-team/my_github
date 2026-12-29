#pragma once
#include "github.hpp"
#include <functional>
#include <string_view>
#include <git2.h>

namespace mygh {
// The request carries only the selected public key. A platform vault supplies
// the signing operation separately, scoped to the confirmed profile.
struct CommitSigner {
    std::string publicKey;
    std::function<std::string(std::string_view)> sign;
};
namespace gitdetail {
Json signingPolicy(git_repository* repo);
Json initialSigningPolicy(git_config* snapshot);
void checkSigning(git_repository* repo,const Json& request,const CommitSigner* signer);
void signedObject(git_oid& id,git_repository* repo,git_commit* tip,git_tree* tree,
    git_signature* committer,const Json& request,const CommitSigner& signer);
}
}
