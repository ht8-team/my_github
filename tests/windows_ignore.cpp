#include "ignore.hpp"
#include "local.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace mygh;
namespace fs=std::filesystem;
int main() {
    auto folder=fs::temp_directory_path()/(L"mygh 规则 "+std::to_wstring(GetCurrentProcessId()));
    if(!fs::create_directory(folder))return 1;
    struct Cleanup {fs::path path;~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}} cleanup{folder};
    auto utf=folder.u8string();
    std::string root(utf.begin(),utf.end());
    auto file=folder/L".gitignore",target=folder/L"sample[1].txt";
    auto read=[&] {
        std::ifstream input(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),{});
    };
    auto call=[&](Json q){return local(root,q);};
    auto status=[&]{return call({{"op","changes"}});};
    if(!call({{"op","init"},{"checked",true}}).at("ok"))return 2;
    std::ofstream(target)<<"keep";
    auto baseline=status();
    Json request={{"op","appendIgnore"},{"version",baseline.at("version")},{"paths",{"sample[1].txt"}},
        {"rules",{"/sample\\[1\\].txt"}},{"choice",0},{"confirmed",true}};
    for(auto bad:std::vector<Json>{{{"confirmed",false}},{{"choice",8}},{{"rules",{"*"}}},
                                  {{"paths",{"absent.txt"}}},{{"version",Json::object()}}}) {
        auto copy=request;copy.update(bad);
        if(call(copy).at("ok") || fs::exists(file))return 3;
    }
    fs::remove(target);
    if(call(request).at("ok") || fs::exists(file))return 4;
    std::ofstream(target)<<"keep";
    if(!call(request).at("ok") || read()!="/sample\\[1\\].txt\n" || !fs::exists(target))return 5;
    fs::remove(file);
    auto source=folder/"source";
    std::ofstream(source)<<"keep";
    fs::create_hard_link(source,file);
    if(call(request).at("ok") || read()!="keep")return 6;
    fs::remove(file);
    for(std::string content:{std::string("a\0b",3),std::string("\xFF\xFE")}) {
        std::ofstream(file,std::ios::binary)<<content;
        if(call(request).at("ok") || read()!=content)return 7;
    }
    std::string bom="\xEF\xBB\xBF";
    std::ofstream(file,std::ios::binary)<<bom<<"# 保留\n!/sample*";
    auto lock=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(lock==INVALID_HANDLE_VALUE)return 8;
    auto refused=call(request);
    CloseHandle(lock);
    if(refused.at("ok") || read()!=bom+"# 保留\n!/sample*")return 9;
    if(!call(request).at("ok") || read()!=bom+"# 保留\n!/sample*\n/sample\\[1\\].txt\n")return 10;
    std::ofstream(file,std::ios::binary)<<"# staged\n";
    if(!call({{"op","stage"},{"version",status().at("version")},{"path",".gitignore"}}).at("ok"))return 11;
    if(call(request).at("ok") || read()!="# staged\n")return 12;
    request["version"]=status().at("version");
    fs::remove(file);
    if(call(request).at("ok") || fs::exists(file))return 13;
    auto opts=gitdetail::ignoreOptions({"!a.c","#b.h","a.c","a.c","c.cpp","d.md","e.txt","f.java",".GITIGNORE","x/.gitignore"});
    if(opts.size()!=6 || opts.front().rules.size()!=7 || opts.at(1).label!=".c" ||
       opts.at(5).label!=".txt" || opts.front().rules.front()!="/!a.c")return 14;
    if(!gitdetail::ignoreOptions({"bad\nline"}).empty() || gitdetail::ignoreOptions({".env"}).size()!=1)return 15;
    std::cout<<"Ignore rules, file sharing and stale selections passed\n";
}
