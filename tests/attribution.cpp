#include "local.hpp"
#include "git_handles.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>

using namespace mygh;
using namespace mygh::gitdetail;
namespace fs=std::filesystem;
static void require(bool ok,int line) {
    if(!ok)throw std::runtime_error("history attribution check failed at line "+std::to_string(line));
}
int main() {
    auto folder=fs::temp_directory_path()/("mygh-credits-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {fs::path dir;~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}} cleanup{folder};
    fs::create_directories(folder);
    auto path=folder.string();
    require(local(path,{{"op","init"}}).value("ok",false),__LINE__);
    Handle<git_repository,git_repository_free> repo;
    check(git_repository_open(repo.out(),path.c_str()));
    Handle<git_index,git_index_free> index;
    check(git_repository_index(index.out(),repo));
    git_oid treeId{};
    check(git_index_write_tree(&treeId,index));
    Tree tree;
    check(git_tree_lookup(tree.out(),repo,&treeId));
    Handle<git_signature,git_signature_free> author;
    check(git_signature_new(author.out(),"Lin Chen","lin@example.invalid",1700000000,0));
    git_oid last{};
    auto append=[&](const std::string& message,const char* name="Lin Chen",const char* email="lin@example.invalid") {
        Handle<git_signature,git_signature_free> signer;
        check(git_signature_new(signer.out(),name,email,1700000100,0));
        Commit prior;
        if(!git_oid_is_zero(&last))check(git_commit_lookup(prior.out(),repo,&last));
        const git_commit* parent=prior;
        check(git_commit_create(&last,repo,"HEAD",author,signer,nullptr,message.c_str(),tree,parent?1:0,parent?&parent:nullptr));
    };
    auto first=[&] {
        auto result=local(path,{{"op","history"},{"attribution",true}});
        require(result.value("ok",false),__LINE__);
        return result.at("rows").front();
    };
    append("只在正文举例\n\nCo-authored-by: Example <example@example.invalid>\n\n还有说明。");
    auto row=first();
    require(row.at("people").size()==1 && row.at("people").front().at("author")==true &&
        row.at("people").front().at("committer")==true && row.at("time")==1700000100 && row.at("authoredAt")==1700000000,__LINE__);
    require(!local(path,{{"op","history"}}).at("rows").front().contains("people"),__LINE__);
    append("多人修改\n\n正文\n\nSigned-off-by: QA <qa@example.invalid>\n"
           "Co-Authored-By: 李琳 <li@example.invalid>\nco-authored-by: 李琳 <li@example.invalid>\n"
           "Co-authored-by: Bad <no mail>\nCo-authored-by: Sam <sam@example.invalid>",
           "Sam","sam@example.invalid");
    row=first();
    const auto& people=row.at("people");
    require(people.size()==3 && people.at(1).at("name")=="李琳" && people.at(1).at("coauthor")==true &&
            people.back().at("coauthor")==true && people.back().at("committer")==true,__LINE__);
    append("两个同名作者\r\n\r\nCo-authored-by: Lin Chen <second@example.invalid>\r\n","Editor","ed@example.invalid");
    row=first();
    require(row.at("people").size()==3 && row.at("people").at(1).at("email")=="second@example.invalid" &&
            row.at("people").back().at("name")=="Editor",__LINE__);
    append("网页提交","GitHub","noreply@github.com");
    require(first().at("people").size()==2,__LINE__);
    Handle<git_remote,git_remote_free> remote;
    check(git_remote_create(remote.out(),repo,"origin","https://github.com/octo-lab/fixture.git"));
    row=first();
    require(row.at("people").size()==1 && row.value("webCommitter",false),__LINE__);
    std::string many="many\n\n";
    for(int i=0;i<70;++i)many+="Co-authored-by: Member <m"+std::to_string(i)+"@example.invalid>\n";
    append(many,"Editor","ed@example.invalid");
    row=first();
    require(row.value("partialPeople",false) && row.at("people").size()==66 &&
            row.at("people").back().at("committer")==true,__LINE__);
    append(std::string(256*1024,'x')+"\n\nCo-authored-by: Omitted <o@example.invalid>");
    row=first();
    require(row.at("people").size()==1 && row.value("partialPeople",false),__LINE__);
    std::cout<<"PASS history attribution for real Git commits and bounded trailer parsing\n";
}
