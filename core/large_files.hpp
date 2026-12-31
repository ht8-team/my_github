#pragma once
#include "git_handles.hpp"
#include "local.hpp"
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
inline void reportCheckout(const CheckoutProgress* progress,CheckoutPhase phase,size_t done=0,size_t total=0) noexcept {
    if(!progress || !*progress)return;
    try {(*progress)(phase,done,total);}
    catch(...) {} // Observers cannot cancel a Git operation or unwind through libgit2.
}
// One instance per tree transition. Never install process-wide Git filters.
struct LfsSwitch {
    explicit LfsSwitch(const Json& request,const CheckoutProgress* observer=nullptr)
        :automatic(request.value("autoLfs",true)),progress(observer){}
    bool automatic;
    const CheckoutProgress* progress;
    CheckoutPhase filePhase=CheckoutPhase::CheckingOut;
    void observe(git_checkout_options& options,CheckoutPhase phase) noexcept {
        if(!progress || !*progress)return;
        filePhase=phase;
        reportCheckout(progress,phase);
        options.progress_payload=this;
        options.progress_cb=[](const char*,size_t done,size_t total,void* payload) noexcept {
            auto& self=*static_cast<LfsSwitch*>(payload);
            reportCheckout(self.progress,self.filePhase,done,total);
        };
    }
    // HEAD still points at the old commit, but the files now match dest.
    // Compare against dest so the safe checkout can actually reverse the move.
    int restore(git_repository* repo,git_commit* head,std::string_view expectedRef,git_commit* dest,git_checkout_options options) {
        Ref actual;
        if(git_repository_head(actual.out(),repo)<0 || !git_reference_target(actual) ||
           !git_oid_equal(git_reference_target(actual),git_commit_id(head)) || expectedRef!=git_reference_name(actual) ||
           git_repository_state(repo)!=GIT_REPOSITORY_STATE_NONE)return -1;
        Tree baseline;
        if(git_commit_tree(baseline.out(),dest)<0)return -1;
        options.baseline=baseline;
        observe(options,CheckoutPhase::Restoring);
        return git_checkout_tree(repo,reinterpret_cast<git_object*>(head),&options);
    }
#ifdef _WIN32
    std::vector<std::pair<std::string,git_oid>> updates;
    git_oid target{};
    int checkout(git_repository*,git_commit*,git_checkout_options);
    void complete(git_repository*,Json&,bool newTree=false);
#else
    int checkout(git_repository* repo,git_commit* dest,git_checkout_options options) {
        observe(options,CheckoutPhase::CheckingOut);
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
