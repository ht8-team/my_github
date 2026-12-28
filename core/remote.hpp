#pragma once
#include "github.hpp"

namespace mygh {
struct Transfer {
    std::atomic_bool cancel{false};
    std::atomic_uint64_t bytes{0};
    // Totals are reported independently. Object and file counts are not
    // comparable and must never be combined into a fabricated percentage.
    std::atomic_uint objects{0},received{0},indexed{0};
    std::atomic_size_t files{0},checkedOut{0};
};
Json remote(const std::string& folder,const Json& profile,const Json& request,
            Transfer& progress,const std::string& caFile={});
}
