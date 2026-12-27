#pragma once
#include <git2.h>
#include <string>
#include <stdexcept>
namespace mygh::gitdetail {
inline void check(int rc,const char* reason="读取本地仓库失败") {
    if(rc<0)throw std::runtime_error(reason);
}
template<class T,auto Release> struct Handle {
    T* ptr=nullptr;
    Handle()=default;
    Handle(const Handle&)=delete;
    ~Handle(){if(ptr)Release(ptr);}
    T** out(){return &ptr;}
    operator T*() const{return ptr;}
};
using Commit=Handle<git_commit,git_commit_free>;
using Tree=Handle<git_tree,git_tree_free>;
using Ref=Handle<git_reference,git_reference_free>;
inline std::string oid(const git_oid* id) {
    char value[GIT_OID_HEXSZ+1]{};
    return git_oid_tostr(value,sizeof value,id);
}
}
