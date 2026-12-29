#pragma once
#include <openssl/evp.h>
#include <memory>
#include <string>
#include <string_view>

namespace mygh::sshsig {
using Key=std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)>;
Key generate();
std::string publicKey(EVP_PKEY* key);
std::string fingerprint(std::string_view publicKey);
std::string signGit(EVP_PKEY* key,std::string_view commit);
}
