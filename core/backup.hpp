#pragma once
#include <string>
#include <vector>
#include "github.hpp"

namespace mygh {
// Caller supplies the application profiles explicitly selected for local backup.
std::vector<unsigned char> makeBackup(const Json& profiles, const std::string& password);
}
