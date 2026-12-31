#include "local.hpp"
#include "git_handles.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;

int main() {
    auto folder=fs::temp_directory_path()/("mygh-moves-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{folder};
    auto call=[&](Json request,DiffContext* context=nullptr) {
        auto result=local(folder.string(),request,nullptr,context);
        if(!result.value("ok",false))throw std::runtime_error(request.dump()+" => "+result.dump());
        return result;
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),folder.string().c_str()));
    Handle<git_config,git_config_free> config;
    check(git_repository_config(config.out(),repo));
    check(git_config_set_bool(config,"core.autocrlf",0));
    check(git_config_set_bool(config,"commit.gpgsign",0));
    check(git_config_set_bool(config,"diff.renames",0));
    auto state=[&]{return call({{"op","changes"}});};
    auto action=[&](const char* operation,Json request=Json::object()) {
        request["version"]=state().at("version");request["op"]=operation;
        return call(request);
    };
    auto stage=[&](const char* path){action("stage",{{"path",path}});};
    auto commit=[&] {
        return action("commit",{{"message","move fixture"},{"author","Eve"},{"email","fixture@example.invalid"}}).at("commit");
    };
    auto write=[&](const char* name,const std::string& data) {
        std::ofstream(folder/name,std::ios::binary)<<data;
    };
    auto source=[](bool edit) {
        std::string data;
        for(int i=1;i<=80;++i)
            data+=edit && i==30?"new workspace value\n":"Entry number "+std::to_string(i)+"\n";
        return data;
    };
    write("old.txt","archived\n");write("source.txt","before copy\n");write("panel.cpp",source(false));
    for(auto name:{"old.txt","source.txt","panel.cpp"})stage(name);
    auto base=commit();
    fs::rename(folder/"old.txt",folder/"new.txt");
    fs::rename(folder/"panel.cpp",folder/"workspace.cpp");
    write("workspace.cpp",source(true));
    fs::copy_file(folder/"source.txt",folder/"backup.txt");
    write("source.txt","after copy\n");
    for(auto name:{"old.txt","new.txt","source.txt","backup.txt","panel.cpp","workspace.cpp"})stage(name);
    auto staged=state();
    if(staged.at("rows").size()!=6 || staged.at("staged")!=6)return 1;
    for(const auto& row:staged.at("rows"))if(row.contains("oldPath"))return 2;
    auto head=commit();
    Json query={{"op","diff"},{"sha",head},{"fileIndex",0},{"includeTotals",true}};
    auto view=call(query);
    const auto& files=view.at("files");
    if(files.size()!=4 || view.at("totals")!=Json{{"added",2},{"removed",2}}) {
        std::cerr<<view.dump()<<std::endl;return 3;
    }
    auto index=[&](const char* path) {
        for(size_t i=0;i<files.size();++i)if(files.at(i).at("title")==path)return i;
        throw std::runtime_error(path);
    };
    for(auto name:{"backup.txt","new.txt"}) {
        bool copy=std::string_view(name)=="backup.txt";
        auto i=index(name);
        auto& row=files.at(i);
        if(row.at("kind")!=(copy?"复制":"重命名") || row.at("oldPath")!=(copy?"source.txt":"old.txt") ||
           row.at("similarity")!=100 || row.at("contentChanged")!=false || row.at("modeChanged")!=false)return 4;
        query["fileIndex"]=i;
        auto item=call(query);
        if(item.at("added")!=0 || item.at("removed")!=0 ||
           item.value("text","").find("内容未变")==std::string::npos)return 5;
    }
    auto i=index("workspace.cpp");
    if(files.at(i).at("oldPath")!="panel.cpp" || files.at(i).at("contentChanged")!=true ||
       files.at(i).at("similarity").get<int>()<50)return 6;
    query["fileIndex"]=i;
    for(bool filter:{false,true}) {
        query["ignoreWhitespace"]=filter;
        DiffContext context;
        auto item=call(query,&context);
        if(item.at("lineSource")!=Json{{"tip",head},{"path","workspace.cpp"},{"after",true},
                                       {"base",base},{"oldPath","panel.cpp"}})return 27;
        if(item.at("files")!=files || item.at("totals")!=view.at("totals") ||
           item.at("added")!=1 || item.at("removed")!=1 || context.size()!=2 ||
           item.value("text","").find("+new workspace value")==std::string::npos)return 7;
    }
    check(git_config_set_string(config,"remote.origin.url","https://github.com/example/preview.git"));
    check(git_config_set_string(config,"remote.origin.fetch","+refs/heads/*:refs/remotes/origin/*"));
    git_oid id{};check(git_oid_fromstr(&id,base.get_ref<const std::string&>().c_str()));
    for(auto ref:{"refs/remotes/origin/main","refs/remotes/origin/review"}) {
        Ref target;check(git_reference_create(target.out(),repo,ref,&id,1,nullptr));
    }
    auto before=state();
    for(auto op:{"pullPreview","syncPreview"}) {
        auto item=action(op,{{"repo","example/preview"},{"base","review"},{"originBranch","main"},
            {"incoming",false},{"fileIndex",i}});
        if(item.at("files")!=files || item.at("totals")!=view.at("totals") ||
           item.value("text","").find("-Entry number 30")==std::string::npos)return 8;
    }
    if(state().at("version")!=before.at("version") || !state().at("rows").empty())return 9;
    fs::rename(folder/"new.txt",folder/"archive.txt");
    stage("new.txt");stage("archive.txt");
    auto stash=action("stash").at("stash");
    auto saved=action("stashPreview",{{"stash",stash},{"fileIndex",0}});
    if(saved.at("files").size()!=1 || saved.at("files").at(0).at("group")!="已暂存" ||
       saved.at("files").at(0).at("oldPath")!="new.txt" ||
       saved.value("text","").find("内容未变")==std::string::npos)return 10;
    action("restoreStash",{{"stash",stash}});
    auto tip=commit();
    auto range=call({{"op","diff"},{"sha",tip},{"fileIndex",0},{"includeTotals",true},{"range",Json::array({tip,head})}});
    if(range.at("files").size()!=4 || range.at("totals")!=view.at("totals"))return 11;
    bool found=false;
    for(auto& row:range.at("files"))if(row.at("title")=="archive.txt" && row.at("oldPath")=="old.txt")found=true;
    if(!found)return 12;
    write("big.bin",std::string(2*1024*1024+1,'x'));stage("big.bin");commit();
    fs::rename(folder/"big.bin",folder/"large.bin");stage("big.bin");stage("large.bin");
    auto large=call({{"op","diff"},{"sha",commit()},{"fileIndex",0},{"includeTotals",true}});
    if(large.at("files").size()!=1 || large.at("files").at(0).at("oldPath")!="big.bin" ||
       large.at("totals")!=nullptr || large.at("added")!=0)return 13;
    write("test.dat",std::string("A\0B",3));
    Json disk={{"op","diff"},{"path","test.dat"}};
    auto added=call(disk);
    if(added.contains("lineKeys") || added.at("binary").contains("before") ||
       added.at("binary").at("after")!=3 || added.at("binary").at("large")!=false)return 14;
    stage("test.dat");commit();
    write("test.dat",std::string("C\0DE",4));
    auto modified=call(disk);
    if(modified.at("binary").at("before")!=3 || modified.at("binary").at("after")!=4)return 15;
    auto version=state().at("version");
    for(auto op:{"applyLines","applyHunk"}) {
        auto attempt=local(folder.string(),{{"op",op},{"staged",false},{"path","test.dat"},{"hunk",0},
            {"lines",Json::array({1})},{"preview",modified.at("text")},{"version",version}});
        if(attempt.at("ok")!=false || state().at("version")!=version)return 16;
    }
    write("test.dat","");
    if(call(disk).at("binary").at("after")!=0)return 17;
    write(".gitattributes","*.opaque -diff\n");
    write("test.opaque","still plain text\n");
    if(call({{"op","diff"},{"path","test.opaque"}}).at("binary").at("after")!=17)return 18;
    write("sample.txt",std::string(2*1024*1024,'x'));
    Json limit={{"op","diff"},{"path","sample.txt"}};
    if(call(limit).contains("binary"))return 19;
    write("sample.txt",std::string(2*1024*1024+1,'x'));
    auto skipped=call(limit);
    if(!skipped.at("binary").at("large").get<bool>() || skipped.at("binary").at("after")!=2097153)return 20;
    std::cout<<"PASS binary sizes, attributes, text limit and whole-file restrictions\n";
    std::cout<<"PASS read-only file moves: exact, edited, copy, range, stash, PR, sync and large blob\n";
}
