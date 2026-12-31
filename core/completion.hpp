#pragma once
#include "github.hpp"
#include <string_view>
#include <vector>

namespace mygh {
struct CommitToken {
    wchar_t trigger=0;
    size_t start=0,end=0;
    std::wstring query;
    bool operator==(const CommitToken&) const=default;
};
CommitToken commitToken(std::wstring_view text,size_t caret);
struct CommitHint {
    std::wstring key,label;
    bool pull=false;
    std::wstring userId{};
};
const std::vector<CommitHint>& commitEmoji();
std::vector<size_t> rankCommitHints(const std::vector<CommitHint>& items,std::wstring query);
bool validGitHubLogin(std::wstring_view login);
std::wstring creditAddress(const CommitHint& user);
// Only compare known GitHub.com noreply formats. No match is proof of ownership.
enum class EmailConflict { none, differentId, differentLogin };
EmailConflict creditConflict(const CommitHint& user,std::wstring_view email);
Json mentionQuery(const std::string& repo);
Json coauthorQuery(const std::string& login);
Json coauthorResult(const Json& response,const std::string& login,const std::string& accountId);
Json commitReferences(const Json& response,bool users,const std::string& self);
}
