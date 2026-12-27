#include "backup.hpp"
#include <zip.h>
#include <iostream>
#include <stdexcept>

void check(bool ok) { if(!ok) throw std::runtime_error("backup roundtrip"); }
void roundTrip(const std::string& pw) {
    using namespace mygh;
    const Json data=Json::array({{{"id","123"},{"login","alice"},{"token","mock-personal-token"}},
        {{"id","ssh-"+std::string(40,'a')},{"login","SSH · a/b"},{"sshRepo","a/b"},{"password","mock-proxy-password"},{"sshKey","synthetic-test"}}});
    bool rejected=false;
    try {makeBackup(data,"");} catch(const std::runtime_error&) {rejected=true;}
    check(rejected);
    const auto bytes=makeBackup(data,pw);
    check(bytes!=makeBackup(data,pw));
    std::string raw(bytes.begin(),bytes.end());
    check(readBackup(raw,pw)==data);
    for(auto invalid:{raw.substr(0,raw.size()-20),raw}) {
        bool failed=false;
        try {readBackup(invalid,invalid.size()==raw.size()?"bad":pw);} catch(...) {failed=true;}
        check(failed);
    }
    auto duplicates=makeBackup(Json::array({data[0],data[0]}),pw);
    bool duplicate=false;
    try {readBackup(std::string(duplicates.begin(),duplicates.end()),pw);}catch(...) {duplicate=true;}
    check(duplicate);
    for (const char* secret:{"mock-personal-token","mock-proxy-password","synthetic-test"})
        check(raw.find(secret)==std::string::npos);
    if(pw.size()>=12) check(raw.find(pw)==std::string::npos);
    auto src=zip_source_buffer_create(bytes.data(),bytes.size(),0,nullptr);
    check(src!=nullptr);
    auto z=zip_open_from_source(src,ZIP_RDONLY,nullptr);
    check(z && zip_get_num_entries(z,0)==1);
    zip_stat_t stat;zip_stat_init(&stat);
    check(zip_stat_index(z,0,0,&stat)==0 && stat.encryption_method==ZIP_EM_AES_256);
    auto read=[&](const char* password){
        auto f=zip_fopen_encrypted(z,"profiles.json",0,password);
        if(!f) return std::string();
        std::string plain(stat.size+1,'\0');
        auto n=zip_fread(f,plain.data(),plain.size());
        int rc=zip_fclose(f);
        if(rc!=0 || n!=static_cast<zip_int64_t>(stat.size))return std::string();
        plain.resize(stat.size);return plain;
    };
    check(read("wrong").empty());
    check(Json::parse(read(pw.c_str())).at("profiles")==data);
    zip_discard(z);
}

int main() {
    roundTrip("7");
    roundTrip("短");
    roundTrip("only-for-test-例子-4321");
    roundTrip(std::string(8192,'x'));
    std::cout<<"AES ZIP roundtrip passed\n";
}
