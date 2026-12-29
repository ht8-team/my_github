#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
// A zero mode removes the path. The blob is already in the repository's ODB.
struct LineEdit {
    git_oid id{};
    uint32_t mode=0;
    void put(git_index* index,const std::string& path) const;
};
bool selectableLines(git_patch* patch,const std::string& path);
// Assemble in memory. A discard review must never persist uncommitted data in the ODB.
std::string selectedLineBytes(git_repository*,git_patch*,const Json& keys,bool reverse);
LineEdit selectedLines(git_repository* repo,git_patch* patch,const Json& keys,bool reverse);
}
