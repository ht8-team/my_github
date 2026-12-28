#include "local.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs=std::filesystem;
using mygh::Json;
int main() {
    auto folder=fs::temp_directory_path()/("mygh-identity-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(folder))return 1;
    struct Cleanup {fs::path folder;~Cleanup(){std::error_code ec;fs::remove_all(folder,ec);}} cleanup{folder};
    auto utf=folder.u8string();
    std::string path(utf.begin(),utf.end());
    auto call=[&](Json q,bool expected=true) {
        auto result=mygh::local(path,q);
        if(result.value("ok",false)!=expected) {
            std::cerr<<q.value("op","")<<" failed: "<<result.value("error","unexpected success")<<std::endl;
            std::exit(2);
        }
        return result;
    };
    call({{"op","init"}});
    auto file=folder/".git"/"config",lock=folder/".git"/"config.lock";
    auto bytes=[&] {
        std::ifstream stream(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream),{});
    };
    auto append=[&](const char* data){std::ofstream(file,std::ios::app|std::ios::binary)<<data;};
    append("\n[mygithub]\n\tmarker = untouched\n[user]\n\tname = Original\n");
    Json read={{"op","repositoryIdentity"}};
    auto before=call(read).at("review");
    if(before.at("local")!=Json{{"name","Original"}} || before.dump().find("untouched")!=std::string::npos)return 3;
    Json write={{"op","saveRepositoryIdentity"},{"review",before},{"custom",true},{"name","陈琳"},{"email","lin@example.invalid"}};
    auto original=bytes();
    call(write,false);
    write["confirmed"]=true;
    for(auto invalid:{"bad","<a@b>","a b@c","a@b@c","@b","a@","a@b\nc"}) {
        auto q=write;q["email"]=invalid;call(q,false);
    }
    for(auto invalid:{""," ","<a>","a\nb","x\ty"}) {
        auto q=write;q["name"]=invalid;call(q,false);
    }
    std::ofstream(lock)<<"owner";
    call(write,false);
    if(!fs::exists(lock) || original!=bytes())return 4;
    fs::remove(lock);
    auto updated=call(write);
    if(updated.at("author")!="陈琳" || updated.at("email")!="lin@example.invalid")return 5;
    auto edited=bytes();
    auto after=call(read).at("review");
    write["name"]="stale";
    for(int i=0;i<8;++i) {
        auto refusal=call(write,false);
        if(refusal.value("error","").find("身份已变化")==std::string::npos ||
           edited!=bytes() || fs::exists(lock) || call(read).at("review")!=after)return 6;
    }
    write["review"]=after;write["custom"]=false;
    call(write);
    auto restored=call(read).at("review");
    if(!restored.at("local").empty() || restored.at("defaults")!=before.at("defaults") ||
       bytes().find("untouched")==std::string::npos || fs::exists(lock))return 7;
    std::ofstream(folder/".git"/"included")<<"[user]\n\tname = Included\n";
    auto base=bytes();
    append("\n[include]\n\tpath = included\n");
    call(read,false);
    std::ofstream(file,std::ios::binary)<<base;
    append("\n[user]\n\tname = One\n\tname = Two\n");
    call(read,false);
    if(fs::exists(lock))return 8;
}
