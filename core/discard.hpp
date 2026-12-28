#pragma once
#include "github.hpp"
#include <git2.h>

namespace mygh::gitdetail {
Json changeFiles(git_repository*,git_index*,git_tree*,git_status_list*,const std::string&,const Json&);
}
