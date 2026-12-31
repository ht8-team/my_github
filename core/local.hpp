#pragma once
#include "github.hpp"
#include <functional>
#include <vector>
#include <set>
#include <string_view>

namespace mygh {
// UTF-8 worktree paths. No network, Git executable or account credentials.
struct CommitSigner;
// Reload a bounded prefix when restoring a history view. Normal paging
// continues in fixed batches, including after a restored prefix.
inline constexpr size_t historyPageSize=100,historyRestoreLimit=2000;
struct ImageDiff {
    std::vector<unsigned char> before,after;
    bool oversized=false;
    bool cachedBefore=false,cachedAfter=false;
    std::string lfsIssue;
};
// Read-only omitted lines, separate from the patch consumed by Git mutations.
// beforeHunk == hunk count denotes the end of the file.
struct DiffGap {
    size_t beforeHunk;
    int oldStart,newStart;
    std::vector<std::string> lines;
    bool missingFinalLF=false;
};
using DiffContext=std::vector<DiffGap>;
// Synchronous, per request. Only file transitions have libgit2 step counts.
enum class CheckoutPhase {Checking,Stashing,CheckingOut,UpdatingHead,Lfs,Restoring};
using CheckoutProgress=std::function<void(CheckoutPhase,size_t,size_t)>;
Json local(const std::string& folder,const Json& request,ImageDiff* images=nullptr,DiffContext* context=nullptr,
           const CommitSigner* signer=nullptr,const CheckoutProgress* progress=nullptr);
std::string historyUrl(const std::string& repository,const Json& row,const std::string& gitPath={});
struct HistoryReference {
    size_t start,end;
    std::string url;
    // Only explicit URLs from the message require a destination preview.
    std::string host;
};
using IssueReference=HistoryReference;
std::vector<HistoryReference> historyReferences(std::wstring_view text,const std::string& repository);
std::vector<IssueReference> issueReferences(std::wstring_view text,const std::string& repository);
std::vector<std::string> tagSuggestions(const std::set<std::string>& names,const std::string& query);
bool validTagName(const std::string& name);
bool validBranchName(const std::string& name);
}
