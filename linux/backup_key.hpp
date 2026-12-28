#pragma once
#include <linux/keyctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cerrno>
#include <string>

// Interactive sessions only. The kernel owns the secret and its lifetime.
// Never fall back to an unencrypted file or change a pipe's input order.
namespace backupkey {
inline std::string label(){return "team.ht8.mygithub.backup.v1."+std::to_string(getuid());}
inline long find() {
    return syscall(SYS_keyctl,KEYCTL_SEARCH,KEY_SPEC_SESSION_KEYRING,"user",label().c_str(),0);
}
inline std::string read() {
    if(!isatty(STDIN_FILENO))return {};
    long key=find();
    if(key<0)return {};
    long size=syscall(SYS_keyctl,KEYCTL_READ,key,nullptr,0);
    if(size<=0)return {};
    std::string value(size,'\0');
    if(syscall(SYS_keyctl,KEYCTL_READ,key,value.data(),value.size())!=size)return {};
    return value;
}
inline bool remember(const std::string& value) {
    if(!isatty(STDIN_FILENO))return true;
    return syscall(SYS_add_key,"user",label().c_str(),value.data(),value.size(),KEY_SPEC_SESSION_KEYRING)>=0;
}
inline bool forget() {
    long key=find();
    if(key<0)return errno==ENOKEY;
    return syscall(SYS_keyctl,KEYCTL_UNLINK,key,KEY_SPEC_SESSION_KEYRING)==0;
}
}
