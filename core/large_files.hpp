#pragma once
#include "git_handles.hpp"
#include "github.hpp"
#include <optional>
#include <functional>
#include <string_view>
#include <vector>

namespace mygh { struct GitHttp; }
namespace mygh::gitdetail {
struct LfsPointer {
    std::string oid;
    uint64_t size;
};
std::optional<LfsPointer> lfsPointer(std::string_view text);
bool cachedLfsImage(std::vector<unsigned char>& bytes,git_repository* repo,const LfsPointer& pointer,size_t limit);
bool hydratedMatch(git_repository* repo,const git_diff_delta* delta);
// One instance per tree transition. Never install process-wide Git filters.
struct LfsSwitch {
    explicit LfsSwitch(const Json& request):automatic(request.value("autoLfs",true)){}
    bool automatic;
#ifdef _WIN32
    std::vector<std::pair<std::string,git_oid>> updates;
    git_oid target{};
    int checkout(git_repository*,git_commit*,git_checkout_options);
    void complete(git_repository*,Json&,bool newTree=false);
#else
    int checkout(git_repository* repo,git_commit* dest,git_checkout_options options) {
        return git_checkout_tree(repo,reinterpret_cast<git_object*>(dest),&options);
    }
    void complete(git_repository*,Json&,bool=false) {}
#endif
};
#ifdef _WIN32
void uploadLfs(git_repository* repo,git_remote* server,GitHttp& http,const git_oid& oldTip,
               const std::string& commit,const std::function<void()>& recheck);
Json fetchLfs(git_repository* repo,GitHttp& http,const Json& request);
Json checkoutLfs(git_repository* repo,git_index* index,const Json& request);
Json stageLfs(git_repository* repo,git_index* index,const git_diff_delta* delta,const Json& request);
#endif
bool lfsFilter(git_repository* repo,const char* path,bool staged);
void inspectSize(Json& row,git_repository* repo,const git_diff_delta* delta,bool staged,Json* stamps=nullptr);
void checkFileWrite(git_repository* repo,const git_diff_delta* delta,bool staged,const Json* selection);
}
