#pragma once
#include "local.hpp"
#include <git2.h>

namespace mygh::gitdetail {
// Checkout callbacks and stash preflight can report the same path more
// than once. Limit only the displayed list, never the safety checks.
struct BlockedFiles {
    static constexpr size_t limit=10000;
    std::set<std::string> paths;
    bool truncated=false;
    void add(const char* path) noexcept;
    void describe(Json& result) const;
};

// Per checkout. Only paths reported as conflicts by SAFE checkout belong in
// the dialog. The stash, in contrast, would consume all local changes.
struct CheckoutConflicts {
    void observe(git_checkout_options& options);
    Json failure(git_repository*,git_commit* dest,const Json& request,int rc,bool stashed) const;
    static void verifyRetry(git_repository*,git_commit* dest,const Json& request);
private:
    BlockedFiles blocked;
    Json snapshot(git_repository*,git_commit* dest,const Json& request) const;
};
}
