#include "../windows/signing_key.hpp"
#include "git_handles.hpp"
#include "local.hpp"
#include <fstream>
#include <iostream>

using namespace mygh;
using namespace mygh::gitdetail;
static void expect(bool ok,int line) {
    if(!ok){std::cerr<<"signing check failed at "<<line<<std::endl;std::exit(1);}
}
int main() {
    auto call=[](const Json& q,const CommitSigner* signer=nullptr) {
        auto result=local(".",q,nullptr,nullptr,signer);
        if(!result.at("ok").get<bool>())throw std::runtime_error(result.value("error",""));
        return result;
    };
    call({{"op","init"}});
    Handle<git_repository,git_repository_free> repo;
    Handle<git_config,git_config_free> config;
    check(git_repository_open(repo.out(),"."));
    check(git_repository_config(config.out(),repo));
    auto set=[&](const char* key,const std::string& value){check(git_config_set_string(config,key,value.c_str()));};
    // The independent Git verifier suppresses system config. Make libgit2's
    // treatment of the fixture's Windows line endings explicit as well.
    set("core.autocrlf","false");
    set("core.filemode","false");
    set("user.name","Fixture");set("user.email","fixture@example.invalid");
    auto state=[&](){return call({{"op","changes"}});};
    auto request=[&](const char* message,const char* file) {
        return Json{{"op","commit"},{"message",message},{"version",state().at("version")},{"confirmed",true},
            {"files",Json::array({Json{{"path",file},{"staged",false}}})}};
    };
    auto first=signing::create("10"),other=signing::create("20");
    auto signer=signing::bindKey("10",first);
    auto wrong=signing::bindKey("20",first);
    auto mismatch=signing::bindKey("10",{first.publicKey,signing::create("10").sealed});
    auto damaged=first;damaged.sealed[damaged.sealed.size()/2]='!';
    auto broken=signing::bindKey("10",damaged);
    std::ofstream("../allowed",std::ios::binary)<<"fixture@example.invalid "<<first.publicKey<<"\n";
    std::ofstream("../fixture.pub",std::ios::binary)<<first.publicKey<<"\n";
    std::ofstream("../fp",std::ios::binary)<<sshsig::fingerprint(first.publicKey);
    std::ofstream("root.txt",std::ios::binary)<<"one\n";
    auto q=request("首次签名","root.txt");
    auto reject=[&](const CommitSigner* candidate,int line) {
        auto before=state().at("version");
        auto r=local(".",q,nullptr,nullptr,candidate);
        expect(!r.value("ok",false) && state().at("version")==before,line);
    };
    set("commit.gpgsign","invalid");reject(nullptr,__LINE__);
    set("commit.gpgsign","true");set("gpg.format","openpgp");reject(nullptr,__LINE__);
    q["signingKey"]=first.publicKey;
    reject(&signer,__LINE__);
    set("gpg.format","ssh");
    reject(nullptr,__LINE__);reject(&wrong,__LINE__);reject(&mismatch,__LINE__);reject(&broken,__LINE__);
    q["confirmed"]=false;reject(&signer,__LINE__);q["confirmed"]=true;
    set("user.signingkey","key::"+other.publicKey);
    reject(&signer,__LINE__);
    set("user.signingkey","key::"+first.publicKey+" local fixture");
    expect(state().at("signingPolicy").value("expected","")==first.publicKey,__LINE__);
    auto root=call(q,&signer);
    expect(root.value("signed",false) && !state().at("undo").contains("message"),__LINE__);
    std::ofstream("pending.txt",std::ios::binary)<<"keep staged\r\n";
    call({{"op","stage"},{"path","pending.txt"},{"version",state().at("version")}});
    std::ofstream("second.txt",std::ios::binary)<<"selected\n";
    q=request("second","second.txt");
    reject(nullptr,__LINE__);
    q["signingKey"]=first.publicKey;
    auto second=call(q,&signer);
    expect(second.value("signed",false) && state().at("staged")==1,__LINE__);
    set("commit.gpgsign","false");
    std::ofstream("third.txt",std::ios::binary)<<"third\n";
    q=request("before amend","third.txt");
    q["author"]="Original Author";q["email"]="original@example.invalid";
    auto original=call(q);
    q={{"op","amend"},{"message","amended\n\n详细说明"},{"version",state().at("version")},
       {"confirmed",true},{"sha",original.at("commit")},{"files",Json::array()},{"signingKey",first.publicKey}};
    reject(&wrong,__LINE__);
    auto amended=call(q,&signer);
    expect(amended.value("signed",false) && state().at("staged")==1,__LINE__);
    q["version"]=state().at("version");q["sha"]=amended.at("commit");q["message"]="do not rewrite";
    reject(&signer,__LINE__);
    q={{"op","commit"},{"message","Marker\n\nSigned-off-by: Fixture <fixture@example.invalid>"},
       {"version",state().at("version")},{"files",Json::array()},{"count",0},{"emptyCommit",true},
       {"signingKey",first.publicKey},{"confirmed",true}};
    reject(&wrong,__LINE__);
    auto marker=call(q,&signer);
    expect(marker.value("signed",false) && marker.value("emptyCommit",false) && state().at("staged")==1,__LINE__);
    std::cout<<"PASS SSH signing, policy, selection, amend, empty commit and profile isolation\n";
}
