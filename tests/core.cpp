#include "github.hpp"
#include <cstdlib>
#include <future>
#include <iostream>

using namespace mygh;
void require(bool ok, const char* msg) {
    if (!ok) { std::cerr << msg << '\n'; std::exit(1); }
}
int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--readme") {
        const char* token = std::getenv("MYGH_CI_READ_TOKEN");
        require(token != nullptr, "missing Actions read-only token");
        Json profile = {{"id","ci"}, {"token",token}};
        auto r = execute(profile, {{"op","files"},{"repo","ht8-team/my_github"},{"path","README.md"}});
        require(r.value("verified",false) && r.value("text","").starts_with("# MyGitHub"), "GitHub README");
        return 0;
    }
    if (argc == 4) {
        auto probe = [&](int index) {
            Json p = {{"mode", index == 1 ? "http" : "socks5"}, {"host", "127.0.0.1"},
                      {"port", std::stoi(argv[index])}, {"token", "test" + std::to_string(index)},
                      {"id", std::to_string(index)}};
            auto r = execute(p, {{"op", "check"}}, argv[3]);
            if (!r.at("ok").get<bool>()) std::cerr << r.dump() << '\n';
            require(r.value("login", "") == "user" + std::to_string(index), "identity");
            auto started = execute(p,{{"op","deviceStart"},{"client","localfixture"}},argv[3]);
            require(started.value("code","")=="TEST-CODE", "OAuth device code");
            auto grant = execute(p,{{"op","devicePoll"},{"client","localfixture"},{"device",started.at("device")}},argv[3]);
            require(grant.value("token","")=="test-only", "OAuth grant");
            Json draft = {{"op","createIssue"},{"repo","example/testing"},{"title","Fixture"},{"body","UI test"}};
            require(!execute(p,draft,argv[3]).at("ok").get<bool>(), "missing confirmation");
            draft["confirmedId"] = p["id"];
            require(execute(p,draft,argv[3]).value("url","") == "fixture", "mock issue submission");
            p["id"] = "999";
            require(!execute(p, {{"op","check"}}, argv[3]).at("ok").get<bool>(), "mismatched id");
        };
        auto a = std::async(std::launch::async, probe, 1);
        probe(2);
        a.get();
        return 0;
    }
    const auto url = authorizationUrl("https://github.com/login/oauth/authorize?client_id=exampleABC&state=a%2Bb&login=old&prompt=none", "alice");
    require(url=="https://github.com/login/oauth/authorize?client_id=exampleABC&state=a%2Bb&prompt=select_account&login=alice","preserve state and suggest account");
    require(authorizationUrl("", "bob")=="https://github.com/login/device", "manual device authorization");
    for(const auto& bad:{"https://github.com.example.org/login/oauth/authorize?client_id=exampleABC",
                         "https://github.com/login/oauth/authorize?client_id=exampleABC&access_token=x",
                         "https://github.com/login/oauth/authorize?client_id=exampleABC&client_id=otherABC"}) {
        require(!execute({{"login","bob"}},{{"op","authorize"},{"link",bad}}).value("ok",true),"reject invalid handoff");
    }
    require(deviceResult({{"error","slow_down"}},false,5)["interval"]==10,"backoff");
    require(deviceResult({{"error","authorization_pending"}},false,7)["interval"]==7,"pending");
    require(deviceResult({{"access_token","fixture"}},false,5)["token"]=="fixture","approved");
    require(blobId("hello\n") == "ce013625030ba8dba906f756967f9e9ca394464a", "Git blob hash");
    Json q = {{"op","files"},{"repo","alice/repo"},{"path","a/b #1.txt"}};
    require(endpoint(q) == "/repos/alice/repo/contents/a/b%20%231.txt", "path escaping");
    Json data = {{"sha",blobId("hello\n")},{"encoding","base64"},{"size",6},{"content","aGVs\nbG8K"}};
    require(render(q,data).at("text") == "hello\n", "file preview");
    data["sha"] = "wrong";
    bool rejected = false;
    try { render(q,data); } catch (const std::runtime_error&) { rejected = true; }
    require(rejected, "reject invalid blob");
    require(!execute({{"token","x\r\nHeader"}},{{"op","check"}}).at("ok").get<bool>(), "token validation");
    require(!execute({{"mode","http"},{"host","a/b"},{"port",8080},{"token","fake"}},{{"op","check"}}).at("ok").get<bool>(), "invalid proxy");
    require(!execute(Json::object(),{{"op","repos"}}).at("ok").get<bool>(), "unverified account");
    auto list = render({{"op","repos"}}, Json::array({Json{{"full_name","a/b"},{"language",nullptr}}}));
    require(list["rows"][0]["next"]["repo"] == "a/b", "repo navigation");
    std::cout << "Core checks passed\n";
}
