#pragma once
#include "git_handles.hpp"
#include "github.hpp"
#include <optional>
#include <string_view>
#include <vector>

namespace mygh::gitdetail {
struct LfsPointer {
    std::string oid;
    uint64_t size;
};
std::optional<LfsPointer> lfsPointer(std::string_view text);
bool cachedLfsImage(std::vector<unsigned char>& bytes,git_repository* repo,const LfsPointer& pointer,size_t limit);
bool hydratedMatch(git_repository* repo,const git_diff_delta* delta);
#ifdef _WIN32
Json checkoutLfs(git_repository* repo,git_index* index,const Json& request);
Json stageLfs(git_repository* repo,git_index* index,const git_diff_delta* delta,const Json& request);
#endif
bool lfsFilter(git_repository* repo,const char* path,bool staged);
void inspectSize(Json& row,git_repository* repo,const git_diff_delta* delta,bool staged);
void checkFileWrite(git_repository* repo,const git_diff_delta* delta,bool staged,const Json* selection);
}
