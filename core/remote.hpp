#pragma once
#include "github.hpp"

namespace mygh {
struct Transfer {
    std::atomic_bool cancel{false};
    std::atomic_uint64_t bytes{0};
};
// Accept owner/repo or a GitHub HTTPS URL. Never accept embedded credentials.
std::string githubRepository(std::string input);
Json remote(const std::string& folder,const Json& profile,const Json& request,
            Transfer& progress,const std::string& caFile={});
}
