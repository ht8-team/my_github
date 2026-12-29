#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
struct WorktreeEdit {
    std::string before,after;
    bool removed,missing;
};
WorktreeEdit reviewLines(git_repository*,git_index*,const std::string&,const Json&);
Json changeFiles(git_repository*,git_index*,git_tree*,git_status_list*,const std::string&,const Json&);
}
