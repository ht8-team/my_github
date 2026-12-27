#pragma once
#include <nlohmann/json.hpp>
#include <string>

namespace mygh {
using Json = nlohmann::json;
// Profiles are passed by value from a platform vault. No global active account.
Json execute(const Json& profile, const Json& request, const std::string& caFile = {});
std::string blobId(const std::string& contents);
std::string encode(const std::string& text);
Json render(const Json& request, const Json& response);
std::string endpoint(const Json& request);
}
