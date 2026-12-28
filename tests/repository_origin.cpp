#include "local.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
using mygh::Json;
int main() {
    auto dir=fs::temp_directory_path()/("mygh-origin-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(dir))return 1;
    struct Cleanup {fs::path folder;~Cleanup(){std::error_code ec;fs::remove_all(folder,ec);}} cleanup{dir};
    auto utf=dir.u8string();
    std::string path(utf.begin(),utf.end());
    auto call=[&](Json q,bool ok=true) {
        auto result=mygh::local(path,q);
        if(result.value("ok",false)!=ok) {
            std::cerr<<q.at("op")<<" failed: "<<result.value("error","unexpected success")<<std::endl;
            std::exit(2);
        }
        return result;
    };
    call({{"op","init"}});
    auto git=dir/".git",config=git/"config",lock=git/"config.lock";
    auto bytes=[](const fs::path& file) {
        std::ifstream input(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),{});
    };
    auto write=[](const fs::path& file,const std::string& value) {
        fs::create_directories(file.parent_path());
        std::ofstream(file,std::ios::binary)<<value;
    };
    Json read={{"op","repositoryOrigin"}},status={{"op","changes"}};
    auto before=call(read).at("review");
    if(before.at("url")!="" || before.at("count")!=0)return 3;
    Json save={{"op","saveRepositoryOrigin"},{"review",before},{"url","owner/first"}};
    auto initial=bytes(config);
    call(save,false);
    save["confirmed"]=true;
    for(auto bad:{"","git@github.com:owner/project","https://github.com.evil.test/user/repo",
          "https://private@github.com/owner/repo","owner/repo.git.git","owner/repo?key=private"}) {
        auto q=save;q["url"]=bad;
        if(call(q,false).dump().find("private")!=std::string::npos)return 4;
    }
    write(lock,"busy");call(save,false);
    if(bytes(lock)!="busy" || bytes(config)!=initial)return 5;
    fs::remove(lock);
    if(call(save).at("repo")!="owner/first")return 6;
    call(save,false);
    auto first=call(read).at("review");
    auto base=bytes(config);
    if(first.at("url")!="https://github.com/owner/first.git" || base.find("+refs/heads/*:refs/remotes/origin/*")==base.npos)return 7;
    for(auto invalid:{"url = https://github.com/another/repo","pushurl = https://private@github.com/another/repo",
                     "fetch = +refs/heads/*:refs/remotes/extra/*","mirror = true"}) {
        write(config,base+"\n[remote \"origin\"]\n\t"+invalid+"\n");
        if(call(read,false).dump().find("private")!=std::string::npos)return 8;
    }
    write(config,initial+"\n[remote \"origin\"]\n url = https://private@github.com/owner/first.git\n");
    if(call(read,false).dump().find("private")!=std::string::npos)return 9;
    write(config,base+"\n[url \"https://private@example.invalid/\"]\n insteadOf = https://github.com/\n");
    call(read,false);
    write(config,base);
    write(dir/"file.txt","original\n");
    call({{"op","commit"},{"version",call(status).at("version")},{"message","first"},{"author","Fixture"},
          {"email","test@example.invalid"},{"files",Json::array({{{"path","file.txt"},{"staged",false}}})}});
    auto state=call(status);
    auto head=state.at("version").at("head").get<std::string>()+"\n";
    save["review"]=first;save["url"]="https://github.com/team/second.git";
    auto main=git/"refs/remotes/origin/main",symbol=git/"refs/remotes/origin/HEAD";
    write(main,head);
    call(save,false);
    write(symbol,"ref: refs/remotes/origin/main\n");
    write(git/"refs/remotes/origin/feature/topic",head);
    write(git/"refs/mygithub/pulls/42",head);
    auto parent=git/"refs/mygithub/parents/101-202/heads/main";
    write(parent,head);
    auto reviewed=call(read).at("review");
    if(reviewed.at("count")!=5)return 10;
    save["review"]=reviewed;
    auto root=git/"refs/mygithub/origins"/reviewed.at("digest").get<std::string>();
    write(main.string()+".lock","busy");
    call(save,false);
    if(bytes(main)!=head || bytes(config)!=base || fs::exists(lock))return 11;
    fs::remove(main.string()+".lock");
    auto conflict=root/"heads/main";
    write(conflict,std::string(40,'1')+"\n");
    call(save,false);
    if(bytes(main)!=head || bytes(config)!=base || fs::exists(lock) || bytes(conflict)==head)return 12;
    fs::remove(conflict);
    write(dir/"file.txt","draft\n");
    if(call(save).at("archived")!=5)return 13;
    auto after=call(status);
    if(after.at("origin")!=Json{{"repo","team/second"}} || !after.at("trackingNames").empty() ||
        !after.at("undo").is_null() || after.at("version")!=state.at("version") || bytes(dir/"file.txt")!="draft\n")return 14;
    if(fs::exists(parent) || bytes(root/"parents/101-202/heads/main")!=head)return 17;
    if(fs::exists(main) || fs::exists(symbol) || fs::exists(git/"refs/mygithub/pulls/42") ||
        bytes(root/"heads/main")!=head || bytes(root/"heads/feature/topic")!=head || bytes(root/"pulls/42")!=head ||
        bytes(root/"heads/HEAD")!="ref: refs/mygithub/origins/"+reviewed.at("digest").get<std::string>()+"/heads/main\n")return 15;
    if(fs::exists(lock) || call(read).at("review").at("count")!=0)return 16;
}
