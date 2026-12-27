#pragma once
#include <string>
#include <vector>
#include "github.hpp"

namespace mygh {
Json readBackup(const std::string& bytes,const std::string& password);
// Caller supplies the application profiles explicitly selected for local backup.
std::vector<unsigned char> makeBackup(const Json& profiles, const std::string& password);
}
