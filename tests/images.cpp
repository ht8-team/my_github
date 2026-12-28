#include "local.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace mygh;
namespace fs=std::filesystem;

int main() {
    auto folder=fs::temp_directory_path()/("mygh-images-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    auto path=folder.string();
    auto call=[&](Json request,ImageDiff* images=nullptr) {
        auto result=local(path,request,images);
        if(!result.at("ok")) {
            std::cerr<<request.dump()<<": "<<result.dump()<<std::endl;
            throw std::runtime_error("image fixture failure");
        }
        return result;
    };
    call({{"op","init"}});
    auto version=[&]{return call({{"op","changes"}}).at("version");};
    const std::string name="art/panel[1].BMP";
    fs::create_directories(folder/"art");
    auto action=[&](const char* op) {
        return call({{"op",op},{"path",name},{"version",version()},{"message","Icon"},
            {"author","Fixture"},{"email","fixture@example.invalid"}});
    };
    using Bytes=std::vector<unsigned char>;
    auto sample=[](unsigned char color) {
        // One uncompressed, 24-bit BMP pixel with DWORD row padding.
        Bytes bytes(58);
        bytes[0]='B';bytes[1]='M';bytes[2]=58;bytes[10]=54;bytes[14]=40;
        bytes[18]=bytes[22]=bytes[26]=1;bytes[28]=24;bytes[34]=4;bytes[54]=color;
        return bytes;
    };
    auto write=[&](const std::string& file,const Bytes& bytes) {
        std::ofstream(folder/file,std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    };
    auto a=sample(17),b=sample(72),c=sample(220);
    ImageDiff output;
    auto pair=[&](Json q,const Bytes& old,const Bytes& updated) {
        q["ignoreWhitespace"]=true;
        auto result=call(q,&output);
        if(output.before==old && output.after==updated && !result.contains("lineKeys") && !result.contains("hunks"))return true;
        std::cerr<<q.dump()<<" old="<<output.before.size()<<" new="<<output.after.size()<<" "<<result.dump()<<std::endl;
        return false;
    };
    Json disk={{"op","diff"},{"path",name}},index=disk;index["staged"]=true;
    write(name,a);
    if(!pair(disk,{},a))return 1;
    action("stage");
    if(!pair(index,{},a))return 2;
    auto first=action("commit").at("commit");
    write(name,b);action("stage");write(name,c);
    auto saved=version();
    if(!pair(index,a,b) || !pair(disk,b,c) || version()!=saved)return 3;
    if(!pair({{"op","diff"},{"sha",first},{"fileIndex",0}},{},a))return 4;
    write("other.bmp",c);
    auto stash=action("stash").at("stash");
    Json stored={{"op","stashPreview"},{"stash",stash},{"fileIndex",0}};
    if(!pair(stored,a,b))return 5;
    stored["fileIndex"]=1;if(!pair(stored,b,c))return 6;
    stored["fileIndex"]=2;if(!pair(stored,{},c))return 7;
    write(name,b);action("stage");
    auto second=action("commit").at("commit");
    fs::remove(folder/name);
    if(!pair(disk,b,{}) || !pair({{"op","diff"},{"sha",second},{"fileIndex",0}},a,b))return 8;
    action("stage");
    if(!pair(index,b,{}))return 9;
    auto third=action("commit").at("commit");
    if(!pair({{"op","diff"},{"sha",third},{"fileIndex",0}},b,{}))return 10;
    std::ofstream(folder/name)<<"version https://git-lfs.github.com/spec/v1\n";
    if(call(disk,&output).value("text","").find("git-lfs")==std::string::npos ||
       !output.before.empty() || !output.after.empty())return 11;
    std::ofstream(folder/name)<<"BMP text, not an encoded bitmap.\n";
    if(call(disk,&output).value("text","").find("BMP text")==std::string::npos || !output.after.empty())return 13;
    write(name,c);fs::resize_file(folder/name,16*1024*1024+1);
    call(disk,&output);
    if(!output.after.empty() || !output.oversized)return 12;
    write(name,a);
    if(!pair(disk,{},a) || output.oversized)return 14;
    return 0;
}
