#pragma once
#include "local.hpp"
#include <git2.h>

namespace mygh::gitdetail {
// Per checkout. Only paths reported as conflicts by SAFE checkout belong in
// the dialog. The stash, in contrast, would consume all local changes.
struct CheckoutConflicts {
    void observe(git_checkout_options& options);
    Json failure(git_repository*,git_commit* dest,const Json& request,int rc,bool stashed) const;
    static void verifyRetry(git_repository*,git_commit* dest,const Json& request);
private:
    std::set<std::string> paths;
    bool truncated=false;
    Json snapshot(git_repository*,git_commit* dest,const Json& request) const;
};
}
