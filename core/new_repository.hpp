#pragma once
#include "github.hpp"
#include "signing.hpp"
#include <array>
#include <filesystem>
#include <functional>
#include <string_view>

namespace mygh::gitdetail {
inline constexpr std::array<std::string_view,8> ignorePresets{
    "", "C++", "Visual Studio", "Android", "Java", "Node", "Python", "Rust"};
inline constexpr std::array<std::string_view,3> licensePresets{"", "MIT", "ISC"};
bool validWindowsName(const std::string& name,bool folder);
std::string initialBranch(const Json& request);
Json repositoryDefaults();
bool moveDirectoryExclusive(const std::filesystem::path& from,const std::filesystem::path& to);
Json previewRepositoryTarget(const std::filesystem::path& target);
void checkRepositoryTarget(const std::filesystem::path& target);
void installRepository(const std::filesystem::path& target,const std::function<void(const std::string&)>& populate);
Json newRepository(const std::string& parent,const Json& request,const CommitSigner* signer);
}
