#pragma once
#include "github.hpp"
#include <curl/curl.h>

namespace mygh {
void configureProxy(CURL* handle, const Json& profile);
std::string sshProfileId(const Json& profile);
Json sshBranches(const Json& profile);
}
