#include "git_handles.hpp"
#include "new_repository.hpp"
#include "local.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>

using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;
std::string pathText(const fs::path& p) {
    auto text=p.u8string();return {text.begin(),text.end()};
}
std::string bytes(const fs::path& p) {
    std::ifstream in(p,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
int main() {
    auto root=fs::temp_directory_path()/("mygh-create-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(root))return 1;
    struct Cleanup {
        fs::path path;
        ~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}
    } cleanup{root};
    auto parent=pathText(root);
    for(bool race:{false,true}) {
        auto output=root/"clone-target";
        bool rejected=false;
        try {
            installRepository(output,[&](const std::string& temp) {
                std::ofstream(fs::u8path(temp)/"file.txt")<<"partial";
                if(!race)throw std::runtime_error("interrupted checkout");
                fs::create_directory(output);
                std::ofstream(output/"existing")<<"original";
            });
        } catch(const std::runtime_error&){rejected=true;}
        if(!rejected || fs::exists(output/"file.txt"))return 21;
        if(race) {
            if(bytes(output/"existing")!="original")return 22;
            fs::remove_all(output);
        }
        if(!fs::is_empty(root))return 23;
    }
    auto request=[&](Json q,bool expected=true) {
        auto result=local(parent,q);
        if(result.value("ok",false)!=expected)throw std::runtime_error(q.dump()+" => "+result.dump());
        return result;
    };
    Json q={{"op","newRepository"},{"name","示例 workspace"},{"description","本地项目"},
        {"author","Lin Chen"},{"email","lin@example.invalid"},{"commit",true},
        {"readme",true},{"ignore","C++"},{"license","MIT"}};
    auto dest=root/fs::u8path("示例 workspace");
    auto preview=request(q);
    if(preview.value("path","")!=pathText(dest) || preview.at("count")!=4 || !fs::is_empty(root))return 2;
    q["confirmed"]=true;
    for(auto invalid:{"",".","..","../escape","d:repo","a/b","a\\b","name.","name "," .git",".GiT","con","prn.txt","Lpt2",".git","nul.abc","a\nb"}) {
        auto bad=q;bad["name"]=invalid;request(bad,false);
    }
    for(auto field:{"license","ignore","email","author","description","name"}) {
        auto bad=q;bad[field]=std::string("x\0y",3);request(bad,false);
    }
    if(!fs::is_empty(root) || local(".",q).value("ok",false))return 3;
    for(auto branch:{"","-bad","HEAD","@","refs/tags/test","refs/heads/main","test.lock","../escape","two words"}) {
        auto invalid=q;
        invalid["initialBranch"]=branch;
        request(invalid,false);
        invalid["confirmed"]=false;
        request(invalid,false);
        auto badInit=local(parent,{{"op","init"},{"initialBranch",branch}});
        if(badInit.value("ok",false) || !fs::is_empty(root))return 17;
    }
    auto custom=q;custom["name"]="topic";custom["initialBranch"]="team/develop";custom["confirmed"]=false;
    if(request(custom).at("branch")!="team/develop" || !fs::is_empty(root))return 18;
    custom["confirmed"]=true;request(custom);
    auto branchState=local(pathText(root/"topic"),{{"op","changes"}});
    if(branchState.at("version").at("branch")!="team/develop" || branchState.at("version").at("head")=="")return 19;
    fs::create_directory(root/"init");
    if(!local(pathText(root/"init"),{{"op","init"},{"initialBranch","trunk"}}).value("ok",false) ||
       local(pathText(root/"init"),{{"op","changes"}}).at("version").at("branch")!="trunk")return 20;
    fs::create_directory(dest);request(q,false);
    if(!fs::is_empty(dest))return 4;
    auto probe=q;probe["confirmed"]=false;
    auto secondName=dest;secondName+="-2";
    if(request(probe,false).value("alternative","")!=pathText(secondName) || fs::exists(secondName))return 24;
    std::ofstream(secondName)<<"occupied";
    auto thirdName=dest;thirdName+="-3";
    if(request(probe,false).value("alternative","")!=pathText(thirdName) || fs::exists(thirdName) ||
       bytes(secondName)!="occupied" || request(q,false).contains("alternative"))return 25;
#ifndef _WIN32
    fs::create_symlink("missing",thirdName);
    if(request(probe,false).value("alternative","")!=pathText(dest)+"-4" || !fs::is_symlink(thirdName))return 26;
    fs::remove(thirdName);
#endif
    fs::remove(secondName);
    std::ofstream(dest/"marker")<<"retain";request(q,false);
    if(bytes(dest/"marker")!="retain")return 5;
    fs::remove_all(dest);
    auto first=std::async(std::launch::async,[&]{return local(parent,q);});
    auto second=local(parent,q);
    if(first.get().value("ok",false)==second.value("ok",false))return 6;
    if(bytes(dest/"README.md")!="# 示例 workspace\n\n本地项目\n" ||
       bytes(dest/".gitignore").find("CMakeFiles/")==std::string::npos ||
       !bytes(dest/"LICENSE").starts_with("MIT License") ||
       bytes(dest/"LICENSE").find("Lin Chen")==std::string::npos ||
       bytes(dest/".gitattributes")!="* text=auto\n")return 7;
    auto state=local(pathText(dest),{{"op","changes"}});
    if(!state.value("ok",false) || state.at("version").at("branch")!="main" ||
       state.at("version").value("head","").size()!=40 || !state.at("rows").empty())return 8;
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),pathText(dest).c_str()));
    git_oid id{};check(git_reference_name_to_id(&id,repo,"HEAD"));
    Commit tip;check(git_commit_lookup(tip.out(),repo,&id));
    if(git_commit_parentcount(tip)!=0 || std::string(git_commit_author(tip)->email)!="lin@example.invalid" ||
       std::string(git_commit_summary(tip))!="Initial commit")return 9;
    Json nested={{"op","newRepository"},{"name","child"}};
    if(!local(pathText(dest),nested).value("nested",false) || fs::exists(dest/"child"))return 13;
    nested["confirmed"]=true;
    if(local(pathText(dest/".git"/"objects"),nested).value("ok",true) || fs::exists(dest/".git"/"objects"/"child"))return 14;
    q["commit"]=false;q["readme"]=false;q["license"]="ISC";q.erase("email");
    for(auto preset:ignorePresets) {
        auto leaf=preset.empty()?std::string("defaults"):std::string(preset);
        q["name"]=leaf;q["ignore"]=std::string(preset);
        auto result=request(q);
        auto path=root/leaf;
        if(fs::exists(path/"README.md") || fs::exists(path/".gitignore")==preset.empty() ||
           !bytes(path/"LICENSE").starts_with("ISC License"))return 10;
        auto pending=local(pathText(path),{{"op","changes"}});
        if(!pending.at("version").value("head","").empty() || pending.at("staged")!=0 ||
           pending.at("rows").size()!=result.at("count").get<size_t>())return 11;
    }
    // This is a separate test process. Point libgit2 at synthetic defaults,
    // including a signing requirement, without changing the machine's Git files.
    std::ofstream(root/".gitconfig")<<"[user]\nname = Demo User\nemail = demo@example.invalid\n[commit]\ngpgSign = true\n";
    check(git_libgit2_opts(GIT_OPT_SET_SEARCH_PATH,GIT_CONFIG_LEVEL_GLOBAL,parent.c_str()));
    auto defaults=local("",{{"op","repositoryDefaults"}});
    if(!defaults.value("signing",false) || defaults.value("user.name","")!="Demo User" ||
       defaults.value("user.email","")!="demo@example.invalid")return 15;
    q.update({{"name","signed"},{"commit",true},{"email","demo@example.invalid"}});
    auto rejected=request(q,false);
    if(rejected.value("error","").find("签名")==std::string::npos || fs::exists(root/"signed"))return 16;
    auto writeConfig=[&](const std::string& options) {
        std::ofstream(root/".gitconfig")<<"[commit]\ngpgSign = true\n[gpg]\nformat = ssh\n"<<options;
    };
    std::string pub="ssh-ed25519 "+std::string(68,'A');
    writeConfig("[user]\nsigningkey = key::"+pub+"\n");
    defaults=local("",{{"op","repositoryDefaults"}});
    if(defaults.at("signingPolicy").value("expected","")!=pub)return 24;
    bool called=false;
    CommitSigner unavailable{pub,[&](std::string_view content)->std::string {
        called=true;
        if(!content.starts_with("tree ") || content.find("\nparent ")!=content.npos ||
           !content.ends_with("\n\nInitial commit"))throw std::runtime_error("unexpected commit");
        throw std::runtime_error("signing cancelled");
    }};
    auto sign=[&]{return local(parent,q,nullptr,nullptr,&unavailable);};
    q["signingKey"]=pub;q["confirmed"]=false;
    if(!sign().value("ok",false) || called || fs::exists(root/"signed"))return 25;
    q["confirmed"]=true;
    request(q,false);
    q["signingKey"]="other";
    if(sign().value("ok",false) || called || fs::exists(root/"signed"))return 26;
    q["signingKey"]=pub;
    if(sign().value("error","")!="signing cancelled" || !called || fs::exists(root/"signed"))return 27;
    called=false;
    writeConfig("[gpg \"ssh\"]\nprogram = external\n");
    if(sign().value("ok",false) || called || fs::exists(root/"signed"))return 28;
    writeConfig("[includeIf \"gitdir:work/\"]\npath = .work.gitconfig\n");
    if(sign().value("error","").find("按目录")==std::string::npos || called || fs::exists(root/"signed"))return 29;
    q["commit"]=false;
    if(sign().value("ok",false) || called || fs::exists(root/"signed"))return 30;
    q.erase("signingKey");request(q);
    for(auto& item:fs::directory_iterator(root))if(pathText(item.path().filename()).starts_with(".mygithub-new-"))return 12;
    std::cout<<"New repository preview, templates, initial commit, signing policy, rollback and concurrent destination checks passed\n";
}
