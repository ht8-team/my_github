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
    auto load=[&]{return call({{"op","readIgnore"}});};
    auto edit=[](const Json& page,const std::string& content) {
        return Json{{"op","saveIgnore"},{"confirmed",true},{"version",page.at("version")},
                    {"review",page.at("review")},{"text",content}};
    };
    if(load().value("ok",false))return 16; // Do not resurrect a tracked deletion.
    fs::create_hard_link(source,file);
    if(load().value("ok",false))return 17;
    fs::remove(file);
    for(auto bad:{std::string("a\0b",3),std::string("\xff"),std::string("a\r\nb\n"),std::string("a\rb"),std::string(262145,'x')}) {
        std::ofstream(file,std::ios::binary)<<bad;
        if(load().value("ok",false) || read()!=bad)return 18;
    }
    auto initial=bom+"# 注释\r\n!keep.log";
    std::ofstream(file,std::ios::binary)<<initial;
    auto doc=load();
    if(!doc.value("ok",false) || !doc.at("bom") || !doc.at("crlf") || !doc.at("staged") ||
       doc.at("text")!="# 注释\r\n!keep.log")return 19;
    auto change=edit(doc,"*.log\r\n!keep.log\r\n");
    for(auto bad:std::vector<Json>{{{"confirmed",false}},{{"version",Json::object()}},{{"text","a\rb"}},
          {{"text",std::string("x\0y",3)}},{{"text",std::string(262145,'q')}}}) {
        auto copy=change;copy.update(bad);
        if(call(copy).at("ok") || read()!=initial)return 20;
    }
    auto indexLock=folder/L".git"/L"index.lock";
    std::ofstream(indexLock)<<"busy";
    if(call(change).at("ok") || read()!=initial || !fs::exists(indexLock))return 21;
    fs::remove(indexLock);
    std::ofstream(file,std::ios::binary)<<"# external\n";
    if(call(change).at("ok") || read()!="# external\n")return 22;
    std::ofstream(file,std::ios::binary)<<initial;
    if(!call(change).at("ok") || read()!=bom+"*.log\r\n!keep.log\r\n" ||
       load().at("version")!=doc.at("version") || fs::exists(indexLock))return 23;
    if(!call(edit(load(),"")).at("ok") || read()!=bom || !fs::is_regular_file(file))return 24;
    std::ofstream(file,std::ios::binary)<<"keep\n";
    if(!call(edit(load(),"# 说明\r\n!keep")).at("ok") || read()!="# 说明\n!keep")return 25;
    auto opts=gitdetail::ignoreOptions({"!a.c","#b.h","a.c","a.c","c.cpp","d.md","e.txt","f.java",".GITIGNORE","x/.gitignore"});
    if(opts.size()!=6 || opts.front().rules.size()!=7 || opts.at(1).label!=".c" ||
       opts.at(5).label!=".txt" || opts.front().rules.front()!="/!a.c")return 14;
    if(!gitdetail::ignoreOptions({"bad\nline"}).empty() || gitdetail::ignoreOptions({".env"}).size()!=1)return 15;
    std::cout<<"Ignore rules, file sharing and stale selections passed\n";
}
