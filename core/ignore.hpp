#pragma once
#include "github.hpp"
#include <git2.h>
#include <string>
#include <vector>

namespace mygh::gitdetail {
struct IgnoreOption {
    enum Kind { files, folder, extension } kind;
    std::string label;
    std::vector<std::string> rules;
};
std::vector<IgnoreOption> ignoreOptions(const std::vector<std::string>& paths);
Json ignoreDocument(git_repository*,git_index*,git_tree*,const std::string&,const Json&,const Json&);
Json appendIgnore(git_repository*,git_index*,git_tree*,git_status_list*,const std::string&,const Json&);
}
