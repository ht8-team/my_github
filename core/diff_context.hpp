#pragma once
#include "local.hpp"
#include <git2.h>

namespace mygh::gitdetail {
void readDiffContext(DiffContext& output,git_repository* repo,git_patch* patch,bool useNew);
}
