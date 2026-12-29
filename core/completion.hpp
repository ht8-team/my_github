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
std::wstring creditAddress(const CommitHint& user);
Json mentionQuery(const std::string& repo);
Json commitReferences(const Json& response,bool users,const std::string& self);
}
