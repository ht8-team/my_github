#pragma once
#include "github.hpp"
#include "git_handles.hpp"
#include <string_view>
#include <vector>

namespace mygh::gitdetail {
struct RebaseInstruction {
    std::string_view action;
    std::string id;
};
// Accept only a literal abbreviated or full object ID. In particular, never
// evaluate a revision expression or use todo text as a displayed commit title.
void appendRebaseSteps(std::vector<RebaseInstruction>& out,std::string_view text,std::string_view comment="#");
Json rebaseQueuePage(git_repository* repo,const std::vector<RebaseInstruction>& steps,size_t position,
                     const std::string& source,const Json& request);
}
