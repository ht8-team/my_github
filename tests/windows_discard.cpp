#include "local.hpp"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace mygh;
namespace fs=std::filesystem;
static std::string utf(const fs::path& path) {
    auto s=path.u8string();return {s.begin(),s.end()};
}
int main() {
    auto root=fs::temp_directory_path()/(L"MyGitHub 还原 "+std::to_wstring(GetCurrentProcessId()));
    if(!fs::create_directory(root))return 1;
    struct Cleanup {fs::path dir;~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}} cleanup{root};
    auto folder=root/"repo",saved=root/"saved";
    fs::create_directory(folder);
    auto call=[&](Json q){return local(utf(folder),q);};
    auto ok=[&](Json q){
        auto r=call(q);
        if(!r.at("ok")){std::cerr<<"Unexpected "<<q.at("op")<<" error "<<r.dump()<<std::endl;std::exit(70);}
        return r;
    };
    auto status=[&]{return ok({{"op","changes"}});};
    auto write=[&](const std::string& name,const std::string& bytes) {
        std::ofstream(folder/fs::u8path(name),std::ios::binary)<<bytes;
    };
    auto read=[&](const std::string& name) {
        std::ifstream in(folder/fs::u8path(name),std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    auto stage=[&](const std::string& name){ok({{"op","stage"},{"path",name},{"version",status().at("version")}});};
    auto plan=[&](Json paths,bool restore=false,bool all=false) {
        return Json{{"op","previewFiles"},{"version",status().at("version")},{"paths",paths},{"restore",restore},
            {"all",all},{"owner","101"},{"recovery",utf(saved)}};
    };
    auto confirm=[&](Json q) {
        auto preview=ok(q);
        q["op"]="changeFiles";q["confirmed"]=true;q["review"]=preview.at("review");
        return q;
    };
    ok({{"op","init"},{"checked",true}});
    write("empty.txt","");
    auto first=confirm(plan({"empty.txt"}));
    if(fs::exists(saved))return 2;
    ok(first);
    if(fs::exists(folder/"empty.txt"))return 3;
    ok(confirm(plan(nullptr,true)));
    if(!fs::exists(folder/"empty.txt") || !read("empty.txt").empty())return 4;
    stage("empty.txt");
    for(auto name:{"a[1].txt","a1.txt","gone","other"}){write(name,"base");stage(name);}
    ok({{"op","commit"},{"version",status().at("version")},{"message","Initial"},
        {"author","Local Fixture"},{"email","fixture@example.invalid"}});
    write("other","other staged");stage("other");write("other","other work");
    write("a[1].txt","stage");stage("a[1].txt");write("a[1].txt","work");
    write("a1.txt","literal");write("added","new");stage("added");
    fs::remove(folder/"gone");
    const std::string binary("data\0\1\n",7);
    write("中文.bin",binary);
    Json paths={"a[1].txt","added","gone","中文.bin"};
    if(call(plan(paths,false,true)).at("ok") || call(plan({"../outside"})).at("ok"))return 5;
    auto before=status();
    auto timed=ok({{"op","changes"},{"fileTimes",true}});
    if(timed.at("rows")!=before.at("rows") || before.contains("fileTimes") ||
       timed.at("fileTimes").at("a[1].txt").at(0)!=4)return 37;
    auto q=confirm(plan(paths));
    auto invalid=q;invalid["confirmed"]=false;
    if(call(invalid).at("ok"))return 6;
    write("a[1].txt","edit after preview");
    if(call(q).at("ok") || read("a[1].txt")!="edit after preview")return 7;
    write("a[1].txt","work");
    auto lock=folder/".git"/"index.lock";
    std::ofstream(lock)<<"busy";
    if(call(q).at("ok") || !fs::exists(lock))return 8;
    fs::remove(lock);
    auto busy=CreateFileW((folder/"added").c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(busy==INVALID_HANDLE_VALUE)return 9;
    auto refused=call(q);CloseHandle(busy);
    if(refused.at("ok") || read("a[1].txt")!="work" || status().at("version")!=before.at("version") ||
       !fs::exists(folder/"added") || fs::exists(lock))return 10;
    ok(q);
    auto after=status();
    if(after.at("staged")!=1 || after.at("rows").size()!=3 || read("a[1].txt")!="base" ||
       read("gone")!="base" || read("a1.txt")!="literal" || read("other")!="other work" ||
       fs::exists(folder/"added") || fs::exists(folder/L"中文.bin") || fs::exists(lock))return 11;
    auto restore=plan(nullptr,true);
    auto another=restore;another["owner"]="102";
    if(call(another).at("ok"))return 12;
    auto ready=confirm(restore);
    write("added","later");
    if(call(ready).at("ok") || read("added")!="later" || read("a[1].txt")!="base")return 13;
    fs::remove(folder/"added");
    ok(ready);
    if(status().at("rows")!=before.at("rows") || read("a[1].txt")!="work" || read("中文.bin")!=binary ||
       read("added")!="new" || fs::exists(folder/"gone") || call(plan(nullptr,true)).at("ok"))return 14;
    if(ok({{"op","changes"},{"fileTimes",true}}).at("rows")!=before.at("rows"))return 38;
    auto diff=ok({{"op","diff"},{"staged",true},{"path","a[1].txt"}});
    if(diff.value("text","").find("+stage")==std::string::npos)return 15;
    auto link=folder/"hardlink";
    fs::create_hard_link(folder/"added",link);
    if(call(plan({"added"})).at("ok"))return 16;
    fs::remove(link);
    auto current=confirm(plan({"added"}));
    write("other","new stage");stage("other");
    if(call(current).at("ok") || read("added")!="new")return 17;
    stage("gone");
    auto beforeAll=status();
    auto all=confirm(plan({"a[1].txt","a1.txt","added","gone","other","中文.bin"},false,true));
    write("unexpected","new");
    if(call(all).at("ok") || read("unexpected")!="new")return 18;
    fs::remove(folder/"unexpected");
    ok(all);
    if(!status().at("rows").empty() || read("gone")!="base")return 19;
    // Restore a second discard first, then resume an already partially
    // restored batch without rewriting the path that matches the original.
    write("empty.txt","second batch");
    ok(confirm(plan({"empty.txt"})));
    ok(confirm(plan(nullptr,true)));
    if(read("empty.txt")!="second batch" || read("other")!="base")return 20;
    write("中文.bin",binary);
    ok(confirm(plan(nullptr,true)));
    write("empty.txt","");
    if(status().at("rows")!=beforeAll.at("rows") || fs::exists(folder/"gone") ||
       read("other")!="new stage" || read("中文.bin")!=binary)return 21;
    // An index version different from HEAD must survive both line discard
    // and recovery. Review never writes a temporary blob to the repository.
    auto linePlan=[&](const std::string& name,Json keys) {
        auto request=plan({name});
        request["lines"]=keys;
        request["preview"]=ok({{"op","diff"},{"path",name},{"staged",false}}).at("text");
        return request;
    };
    auto objects=[&]{
        size_t n=0;
        for(const auto& item:fs::recursive_directory_iterator(folder/".git"/"objects"))if(item.is_regular_file())++n;
        return n;
    };
    auto name="a[1].txt";
    write(".gitattributes","*.txt text eol=crlf\n");
    write(name,"one\r\nold\r\nthree\r\nfour\r\n");stage(name);
    const std::string work="one\r\nnew\r\nthree\r\nadded\r\nfour\r\n";
    write(name,work);
    auto version=status().at("version");
    auto objectCount=objects();
    auto lines=linePlan(name,{-2,2});
    auto discard=confirm(lines);
    if(read(name)!=work || objects()!=objectCount || status().at("version")!=version)return 22;
    for(auto bad:{Json::array(),Json{2,2},Json{0},Json{1},Json{-200}}) {
        auto invalid=lines;invalid["lines"]=bad;
        if(call(invalid).at("ok"))return 23;
    }
    for(auto field:{"all","restore","staged","ignoreWhitespace"}) {
        auto invalid=lines;invalid[field]=true;
        if(call(invalid).at("ok"))return 24;
    }
    auto mixed=lines;mixed["paths"]={name,"other"};
    if(call(mixed).at("ok"))return 25;
    auto swapped=discard;swapped["lines"]={4};
    if(call(swapped).at("ok") || read(name)!=work)return 26;
    write(name,work+"later\r\n");
    if(call(discard).at("ok") || read(name)!=work+"later\r\n")return 27;
    write(name,work);
    if(ok(discard).at("lineCount")!=2 || read(name)!="one\r\nold\r\nthree\r\nadded\r\nfour\r\n" ||
       status().at("version")!=version || objects()!=objectCount)return 28;
    auto recover=confirm(plan(nullptr,true));
    write(name,"later");
    if(call(recover).at("ok") || read(name)!="later")return 29;
    write(name,"one\r\nold\r\nthree\r\nadded\r\nfour\r\n");
    ok(recover);
    if(read(name)!=work || status().at("version")!=version || objects()!=objectCount)return 30;
    ok(confirm(linePlan(name,{4})));
    if(read(name)!="one\r\nnew\r\nthree\r\nfour\r\n")return 31;
    ok(confirm(plan(nullptr,true)));
    fs::remove(folder/name);
    ok(confirm(linePlan(name,{-2})));
    if(read(name)!="old\r\n")return 32;
    ok(confirm(plan(nullptr,true)));
    if(fs::exists(folder/name))return 33;
    write("new.cpp","first\nsecond\nlast");
    ok(confirm(linePlan("new.cpp",{2})));
    if(read("new.cpp")!="first\nlast")return 34;
    ok(confirm(linePlan("new.cpp",{1,2})));
    if(fs::exists(folder/"new.cpp"))return 35;
    ok(confirm(plan(nullptr,true)));ok(confirm(plan(nullptr,true)));
    if(read("new.cpp")!="first\nsecond\nlast" || objects()!=objectCount || status().at("version")!=version)return 36;
    std::cout<<"Discard, rollback, guarded recovery and staged versions passed\n";
}
