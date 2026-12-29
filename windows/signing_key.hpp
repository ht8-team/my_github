#pragma once
#include "../core/signing.hpp"
namespace mygh::sshsig {std::string fingerprint(std::string_view text);}

namespace signing {
struct Key {
    std::string publicKey,sealed;
    bool operator==(const Key&) const=default;
    bool empty() const {return publicKey.empty();}
};
Key create(const std::string& owner);
mygh::CommitSigner bindKey(const std::string& owner,const Key& key);
}
