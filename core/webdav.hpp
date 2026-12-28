#pragma once
#include "github.hpp"

namespace mygh {
// Null profiles downloads a preview. Upload merges by stable GitHub/SSH ID,
// retaining remote-only accounts. The WebDAV credential stays outside the ZIP.
Json syncProfiles(const Json& server,const std::string& password,const Json& profiles,
                  const std::string& caFile={});
}
