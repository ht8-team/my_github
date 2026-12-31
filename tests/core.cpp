#include "github.hpp"
#include <curl/curl.h>
#include <thread>
#include <chrono>
#include <cstdlib>
#include <future>
#include <iostream>

using namespace mygh;
void require(bool ok, const char* msg) {
    if (!ok) { std::cerr << msg << '\n'; std::exit(1); }
}
void browserTest(int port,const char* ca) {
    Json p={{"mode","http"},{"host","127.0.0.1"},{"port",port},{"token","never-forward"}};
    auto begin=[&] {
        auto start=execute(p,{{"op","browserStart"}});
        require(start.value("ok",false),"browser start");
        return start;
    };
    auto flow=begin();
    auto callback=[&](std::string suffix,long status) {
        std::string url=flow.at("url");
        require(url.starts_with("https://github.com/login/oauth/authorize?client_id=localfixture&"),"GitHub only");
        require(url.find("&prompt=select_account&")!=std::string::npos,"browser account chooser");
        require(url.find("code_challenge_method=S256")!=std::string::npos,"PKCE required");
        auto query=[&](std::string key) {
            auto pos=url.find("&"+key+"=");
            require(pos!=std::string::npos,"query parameter");
            pos+=key.size()+2;
            return url.substr(pos,url.find('&',pos)-pos);
        };
        auto redirect=query("redirect_uri");
        char* decoded=curl_easy_unescape(nullptr,redirect.c_str(),0,nullptr);
        std::string local(decoded);curl_free(decoded);
        require(local.starts_with("http://127.0.0.1:") && local.ends_with("/callback"),"loopback only");
        // The mock provider uses the challenge as its synthetic code so it can
        // independently check the verifier received in the exchange POST.
        if(suffix=="&code=")suffix+=query("code_challenge");
        auto path=local+"?state="+query("state")+suffix;
        auto client=std::async(std::launch::async,[path] {
            auto c=curl_easy_init();
            curl_easy_setopt(c,CURLOPT_URL,path.c_str());
            curl_easy_setopt(c,CURLOPT_PROXY,"");
            curl_easy_setopt(c,CURLOPT_TIMEOUT,5L);
            curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,+[](char*,size_t a,size_t b,void*)->size_t{return a*b;});
            auto rc=curl_easy_perform(c);
            long http=0;
            curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&http);
            curl_easy_cleanup(c);
            return rc==CURLE_OK?http:0L;
        });
        Json result;
        for(int i=0;i<200;i++) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            result=execute(p,{{"op","browserPoll"},{"session",flow.at("session")}},ca);
            if(!result.value("pending",false) || client.wait_for(std::chrono::milliseconds(0))==std::future_status::ready)break;
        }
        require(client.get()==status,"loopback status");
        return result;
    };
    require(callback("wrong&code=fake",400).value("pending",false),"ignore wrong state");
    require(callback("&code=fake&code=fake",400).value("pending",false),"reject duplicate");
    auto granted=callback("&code=",200);
    require(granted.value("token","")=="mock-browser","exchange");
    auto poll=[&]{return execute(p,{{"op","browserPoll"},{"session",flow["session"]}},ca);};
    require(!poll().value("ok",true),"single use");
    flow=begin();
    require(!callback("&error=access_denied",200).value("ok",true),"denied");
    flow=begin();
    execute(p,{{"op","browserCancel"},{"session",flow["session"]}});
    require(!poll().value("ok",true),"cancelled");
}
int main(int argc, char** argv) {
    {
        std::string a(40,'a'),b(40,'b'),c(40,'c');
        Json q={{"op","reviewChecks"},{"repo","octo-lab/desktop"},{"shas",Json::array({a,b,c})}};
        auto payload=checkQuery(q);
        require(payload["variables"]["c1"]==b && payload["query"].get<std::string>().find(a)==std::string::npos,"query variables");
        for(auto bad:{Json::array(),Json::array({a,a}),Json::array({"HEAD"}),Json::array({a+"/x"})}) {
            auto invalid=q;invalid["shas"]=bad;
            require(!execute({{"id","1"}},invalid).value("ok",true),"invalid checks query");
        }
        Json reply=Json::parse(R"({"data":{"repository":{"c0":{"statusCheckRollup":null},
            "c1":{"statusCheckRollup":{"state":"PENDING","contexts":{"totalCount":1,"nodes":[{"name":"build","status":"IN_PROGRESS","conclusion":null}]}}},
            "c2":{"statusCheckRollup":null}}}})");
        auto& repo=reply["data"]["repository"];
        repo["c0"]["oid"]=a;repo["c1"]["oid"]=b;repo["c2"]["oid"]=a;
        auto checks=checkResults(q,reply).at("checks");
        require(checks[a]["state"]=="none" && checks[b]["state"]=="pending" && checks[c]["state"]=="unknown","null, pending and mismatched OID");
        reply["errors"]=Json::array({{{"path",Json::array({"repository","c0","statusCheckRollup"})}}});
        require(checkResults(q,reply)["checks"][a]["state"]=="unknown","partial GraphQL error is not an empty rollup");
    }
    {
        Json q={{"op","pullChecks"},{"repo","studio/parent"},{"number","42"},{"headRepo","example/testing"},{"headRef","topic/nav"}};
        for(auto bad:{"","0","-1","04","2147483648","1+"}) {
            auto invalid=q;invalid["number"]=bad;
            bool rejected=false;
            try {checkQuery(invalid);} catch(const std::runtime_error&){rejected=true;}
            require(rejected,"invalid PR check number");
        }
        Json reply=Json::parse(R"({"data":{"repository":{"pullRequest":{"number":42,"state":"OPEN","headRepository":{"nameWithOwner":"Example/Testing"},
            "headRefName":"topic/nav","commits":{"nodes":[{"commit":{"statusCheckRollup":null}}]}}}}})");
        auto& pr=reply["data"]["repository"]["pullRequest"];
        auto& commit=pr["commits"]["nodes"][0]["commit"];
        commit["oid"]=pr["headRefOid"]=std::string(40,'a');
        require(checkResults(q,reply)["state"]=="none","no CI contexts");
        for(auto key:{"headRepo","headRef"}) {
            Json other=q;other[key]=std::string(key)=="headRepo"?"example/other":"topic/Nav";
            require(checkResults(other,reply).at("retired")==true,"fork and case-sensitive branch");
        }
        pr["state"]="MERGED";
        require(checkResults(q,reply).at("retired")==true,"retired PR");
        pr["state"]="OPEN";
        auto rejects=[&] {
            try {checkResults(q,reply);} catch(const std::runtime_error&){return true;}
            return false;
        };
        commit["oid"]=std::string(40,'b');
        require(rejects(),"inconsistent latest PR commit");
        pr["headRefOid"]=commit["oid"];
        require(checkResults(q,reply)["sha"]==commit["oid"],"new head picked up");
        Json action={{"id","node-A"},{"name","build"},{"status","COMPLETED"},{"conclusion","SUCCESS"},
            {"checkSuite",{{"app",{{"slug","github-actions"}}}}}};
        auto parseJob=[&](std::string url) {
            action["detailsUrl"]=url;
            commit["statusCheckRollup"]={{"state","SUCCESS"},{"contexts",{{"totalCount",1},{"nodes",Json::array({action})}}}};
            return checkResults(q,reply).at("items").at(0);
        };
        std::string prefix="https://github.com/Studio/Parent/actions/runs/";
        auto valid=prefix+"52493376973/job/162396878586";
        require(parseJob(valid)["job"]=="162396878586","64-bit Actions job");
        for(auto bad:{prefix+"3/job/0",prefix+"0/job/7",prefix+"3/job/7#fake",prefix+"4/job/05",
                      prefix+"3/job/7777777777777777777777",valid+"/other",valid+"?next=host",
                      std::string("https://github.com/example/testing/actions/runs/3/job/7"),
                      std::string("https://other.example/Studio/Parent/actions/runs/3/job/7")})
            require(!parseJob(bad).contains("job"),"reject ambiguous or external check links");
        action["checkSuite"]["app"]["slug"]="external";
        require(!parseJob(valid).contains("job"),"third party cannot offer Actions reruns");
        reply["errors"]=Json::array({{{"message","partial response"}}});
        require(rejects(),"partial response cannot indicate success");
    }
    if (argc == 2 && std::string(argv[1]) == "--readme") {
        const char* token = std::getenv("MYGH_CI_READ_TOKEN");
        require(token != nullptr, "missing Actions read-only token");
        Json profile = {{"id","ci"}, {"token",token}};
        auto r = execute(profile, {{"op","readme"},{"repo","ht8-team/my_github"},{"ref","main"}});
        require(r.value("verified",false) && r.value("text","").starts_with("# MyGitHub"), "GitHub README");
        const char* sha=std::getenv("GITHUB_SHA");
        require(sha!=nullptr,"missing build SHA");
        auto ci=execute(profile,{{"op","reviewChecks"},{"repo","ht8-team/my_github"},{"shas",Json::array({sha})},{"detailed",true}});
        require(ci.value("ok",false) && ci.at("checks").at(sha).value("state","unknown")!="unknown","GitHub commit rollup");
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
            require(execute(p,{{"op","proxyCheck"}},argv[3]).value("ok",false),"anonymous GitHub API proxy check");
            require(execute(p,{{"op","routeCheck"}},argv[3]).value("ok",false),"anonymous pre-login network check");
            auto started = execute(p,{{"op","deviceStart"},{"client","localfixture"}},argv[3]);
            require(started.value("code","")=="TEST-CODE", "OAuth device code");
            auto grant = execute(p,{{"op","devicePoll"},{"client","localfixture"},{"device",started.at("device")}},argv[3]);
            require(grant.value("token","")=="test-only", "OAuth grant");
            std::string sha(40,'a'),other(40,'b');
            Json checkBatch={{"op","reviewChecks"},{"repo","example/testing"},{"shas",Json::array({sha,other})}};
            auto statuses=execute(p,checkBatch,argv[3]);
            require(statuses.value("ok",false) && statuses["checks"][sha]["state"]=="failure" &&
                statuses["checks"][sha]["total"]==17 && statuses["checks"][sha]["items"][0]["state"]=="success" &&
                statuses["checks"][sha]["items"][1]["state"]=="pending" &&
                statuses["checks"][other]["state"]=="unknown","batched checks through account proxy");
            Json detail={{"op","pullChecks"},{"repo","studio/parent"},{"number","42"},{"headRepo","example/testing"},{"headRef","topic/nav"}};
            auto result=execute(p,detail,argv[3]);
            require(result.value("ok",false) && result["sha"]==sha && result["total"]==103 &&
                result["items"][0]["stepCount"]==102 && result["items"][0]["steps"][0]["seconds"]==63 &&
                result["items"][0]["steps"][1]["state"]=="failure" && !result["items"][0]["steps"][1].contains("seconds") &&
                result["items"][1]["state"]=="pending" && result.dump().find("ignored")==std::string::npos,
                "PR check steps through profile proxy");
            auto plan=detail;
            plan.update({{"op","rerunCheck"},{"name","Native"},{"check","A"},{"sha",sha},{"scope","job"},
                         {"job","162396878586"},{"run","52493376973"},{"confirmedId","wrong"}});
            require(!execute(p,plan,argv[3]).value("ok",true),"rerun must confirm the active user");
            plan["confirmedId"]=p.at("id");
            for(auto key:{"sha","job","run","check"}) {
                auto bad=plan;bad[key]=other;
                require(!execute(p,bad,argv[3]).value("ok",true),"stale check cannot be rerun");
            }
            for(auto scope:{"job","failed","workflow"}) {
                plan["scope"]=scope;
                auto accepted=execute(p,plan,argv[3]);
                require(accepted.value("ok",false) && accepted.value("accepted",false),"confirmed rerun scope");
            }
            require(!execute(p,plan,argv[3]).value("ok",true),"block a superseded workflow attempt");
            require(!execute(p,plan,argv[3]).value("ok",true),"reject unexpected rerun response");
            Json draft = {{"op","createIssue"},{"repo","example/testing"},{"title","Fixture"},{"body","UI test"}};
            require(!execute(p,draft,argv[3]).at("ok").get<bool>(), "missing confirmation");
            draft["confirmedId"] = p["id"];
            require(execute(p,draft,argv[3]).value("url","") == "fixture", "mock issue submission");
            Json change={{"op","mutate"},{"action","read"},{"number","17"},{"confirmedId","wrong"}};
            require(!execute(p,change,argv[3]).value("ok",true),"reject wrong account");
            change["confirmedId"]=p.at("id");
            require(execute(p,change,argv[3]).value("ok",false),"empty patch response");
            change.update({{"action","merge"},{"repo","example/testing"},{"number","8"},{"sha",std::string(40,'b')}});
            require(!execute(p,change,argv[3]).value("ok",true),"reject stale merge");
            change["sha"]=std::string(40,'a');
            require(execute(p,change,argv[3]).value("ok",false),"confirmed merge");
            Json diff={{"op","diff"},{"repo","example/testing"},{"number","8"},{"sha",std::string(40,'b')}};
            require(!execute(p,diff,argv[3]).value("ok",true),"reject stale diff");
            diff["sha"]=std::string(40,'a');
            require(execute(p,diff,argv[3]).value("viewedHead","")==diff.at("sha").get<std::string>(),"bind viewed diff to head");
            auto patch=diff;
            patch.update({{"op","patch"},{"path","one.cpp"}});
            auto lines=execute(p,patch,argv[3]);
            auto note=lines.at("rows").at(1).at("next");
            note.update({{"confirmedId",p.at("id")},{"body","review"}});
            require(execute(p,note,argv[3]).value("ok",false),"post inline note");
            note["sha"]=std::string(40,'b');
            require(!execute(p,note,argv[3]).value("ok",true),"reject stale inline note");
            Json job={{"op","mutate"},{"repo","example/testing"},{"action","dispatch"},{"number","8"},
                {"title","dev/test"},{"body",R"({"mode":"test"})"},{"confirmedId",p.at("id")}};
            require(execute(p,job,argv[3]).value("ok",false),"workflow dispatch");
            Json edit={{"op","mutate"},{"repo","example/testing"},{"action","createFile"},{"path","a b.txt"},
                {"ref","dev/test"},{"title","fixture"},{"body","  hi\r\n"},{"confirmedId",p.at("id")}};
            require(execute(p,edit,argv[3]).value("commit","")==std::string(40,'b'),"create preserves whitespace");
            edit.update({{"action","editFile"},{"sha",std::string(40,'a')}});
            require(execute(p,edit,argv[3]).value("error","").find("409")!=std::string::npos,"edit conflict");
            Json batch={{"op","mutate"},{"action","readPage"},{"confirmedId",p.at("id")},{"threads",Json::array({"17","18","19","20"})}};
            auto partial=execute(p,batch,argv[3]);
            require(!partial.value("ok",true) && partial.at("completed")==2,"stop at first unread failure");
            Json logs={{"op","log"},{"repo","example/testing"},{"number","8"}};
            require(execute(p,logs,argv[3]).value("text","")=="test log line","anonymous log redirect");
            logs["number"]="9";
            auto refused=execute(p,logs,argv[3]);
            require(!refused.value("ok",true) && refused.dump().find("sig=")==std::string::npos,"reject unknown storage");
            auto tools=execute(p,{{"op","repoTools"},{"repo","example/testing"}},argv[3]);
            auto star=tools.at("rows")[0].at("next");
            require(star.at("action")=="unstar" && tools.at("rows")[1]["next"]["action"]=="watch","repo states");
            star["confirmedId"]=p.at("id");
            require(execute(p,star,argv[3]).value("ok",false),"confirmed unstar");
            Json asset={{"op","asset"},{"repo","example/testing"},{"number","1"},{"size",3},
                {"digest","sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"}};
            auto save=[&](bool success) {
                auto file=std::tmpfile();
                require(file!=nullptr,"temporary file");
                auto result=download(p,asset,file,argv[3]);
                require(result.at("ok")==success && result.dump().find("sig=")==std::string::npos,"attachment verification");
                if(success) {
                    rewind(file);
                    char data[3];
                    require(fread(data,1,3,file)==3 && std::string(data,3)==
                        (asset["number"]=="1"?std::string("abc"):std::string("a\0b",3)),"exact attachment bytes");
                }
                fclose(file);
            };
            save(true);
            asset["digest"]="sha256:bad";
            save(false);
            asset["digest"]="";
            asset["number"]="2";
            save(true);
            asset["number"]="3";
            save(false);
            asset["number"]="1";
            asset["size"]=2;
            save(false);
            p["id"] = "999";
            require(!execute(p, {{"op","check"}}, argv[3]).at("ok").get<bool>(), "mismatched id");
        };
        auto a = std::async(std::launch::async, probe, 1);
        probe(2);
        a.get();
        if(!execute(Json::object(),{{"op","loginConfig"}}).value("origin","").empty())browserTest(std::stoi(argv[1]),argv[3]);
        return 0;
    }
    auto md=markdown("# 标题\n\n- [x] **完成**\n\n`code` ![alt](https://example.test/image)\n");
    require(!md.empty() && md[0][0]==17 && md.dump().find("☑")!=std::string::npos &&
        md.dump().find("example.test")==std::string::npos,"native Markdown");
    require(markdown(std::string(524289,'a')).empty(),"large Markdown fallback");
    auto release=render({{"op","release"},{"repo","a/b"}},Json::parse(
        R"({"assets":[{"state":"uploaded","name":"demo","size":3,"id":23,"digest":null},{"state":"open"}]})"));
    require(release["rows"].size()==2 && endpoint(release["rows"][1]["next"])=="/repos/a/b/releases/assets/23","release attachment");
    require(mutation({{"repo","a/b"},{"action","star"}}).path=="/user/starred/a/b","star endpoint");
    require(mutation({{"repo","a/b"},{"action","watch"}}).body.at("subscribed")==true,"watch body");
    require(mutation({{"repo","a/b"},{"action","fork"}}).path=="/repos/a/b/forks","fork endpoint");
    const auto url = authorizationUrl("https://github.com/login/oauth/authorize?client_id=exampleABC&state=a%2Bb&login=old&prompt=none", "alice");
    require(url=="https://github.com/login/oauth/authorize?client_id=exampleABC&state=a%2Bb&prompt=select_account&login=alice","preserve state and suggest account");
    require(authorizationUrl("", "bob")=="https://github.com/login/device", "manual device authorization");
    auto handoff=execute({{"login","alice"}},{{"op","authorize"},{"link",
        "https://github.com/login/oauth/authorize?state=a%2Bb&client_id=exampleABC&redirect_uri=https%3A%2F%2Fexample.test%2Fcallback"}});
    require(handoff.at("clientId")=="exampleABC" && handoff.at("url")==
        "https://github.com/login/oauth/authorize?state=a%2Bb&client_id=exampleABC&redirect_uri=https%3A%2F%2Fexample.test%2Fcallback&prompt=select_account&login=alice",
        "preview the public identifier from the same parse as the outgoing URL");
    require(execute({{"login","bob"}},{{"op","authorize"},{"link",""}}).at("clientId")=="","device page has no application identity");
    for(const auto& bad:{"https://github.com.example.org/login/oauth/authorize?client_id=exampleABC",
                         "https://github.com/login/oauth/authorize?client_id=bad",
                         "https://github.com/login/oauth/authorize?client_id=exampleABC&access_token=x",
                         "https://github.com/login/oauth/authorize?client_id=exampleABC&client_id=otherABC"}) {
        require(!execute({{"login","bob"}},{{"op","authorize"},{"link",bad}}).value("ok",true),"reject invalid handoff");
    }
    require(deviceResult({{"error","slow_down"}},false,5)["interval"]==10,"backoff");
    require(deviceResult({{"error","authorization_pending"}},false,7)["interval"]==7,"pending");
    require(deviceResult({{"access_token","fixture"}},false,5)["token"]=="fixture","approved");
    for(bool disabled:{true,false}) {
        try {
            deviceResult({{"error",disabled?"device_flow_disabled":"incorrect_client_credentials"}},true,5);
            require(false,"accepted invalid OAuth App");
        } catch(const std::runtime_error& error) {
            require(std::string(error.what()).find(disabled?"Enable Device Flow":"Client ID")!=std::string::npos,
                    "OAuth App configuration guidance");
        }
    }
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
    Json catalog={{"op","cloneRepositories"},{"page",2}};
    require(endpoint(catalog)=="/user/repos?sort=full_name&direction=asc&per_page=100&page=2","clone pagination");
    Json sample={{"full_name","Team/Notes"},{"private",true},{"fork",false},{"archived",true},
                 {"clone_url","https://example.invalid/unrelated.git"},{"owner",{{"login","Team"}}}};
    auto directory=render(catalog,Json::array({sample}));
    require(directory.at("repositories").at(0).size()==4 && !directory.at("more") &&
        directory.at("repositories").at(0).at("repo")=="Team/Notes" &&
        directory.at("repositories").at(0).at("archived")==true,"clone metadata only");
    auto catalogPage=Json::array();
    for(int i=0;i<100;++i)catalogPage.push_back(sample);
    require(render(catalog,catalogPage).at("more").get<bool>(),"clone full page");
    for(auto invalid:{"bad","a/../b","a/b.git","https://github.com/a/b","a/b?query"}) {
        sample["full_name"]=invalid;
        bool bad=false;
        try{render(catalog,Json::array({sample}));}catch(const std::runtime_error&){bad=true;}
        require(bad,"only canonical repository names in directory");
    }
    require(!execute(Json::object(),catalog).value("ok",false),"clone list requires a saved profile");
    auto list = render({{"op","repos"}}, Json::array({Json{{"full_name","a/b"},{"language",nullptr}}}));
    require(list["rows"][0]["next"]["repo"] == "a/b", "repo navigation");
    require(list.at("rows")[0]["next"]["op"]=="repo","repository overview");
    auto branch=render({{"op","branches"},{"repo","a/b"}},Json::parse(R"([{"name":"fix/a+b","commit":{"sha":"abc"}}])"));
    auto overview=render(branch["rows"][0]["next"],Json::object());
    require(overview.at("preview")==overview.at("rows")[2].at("next"),"background README follows selected branch");
    require(endpoint(overview["rows"][2]["next"])=="/repos/a/b/readme?ref=fix%2Fa%2Bb","branch readme");
    auto created=[](const std::string& date) {
        Json entry={{"number",9},{"state","open"},{"head",{{"sha",std::string(40,'a')}}},
                    {"base",Json::object()},{"created_at",date}};
        return render({{"op","reviewPulls"},{"repo","a/b"}},Json::array({entry})).at("pulls").at(0);
    };
    require(created("1970-01-02T01:02:03Z").at("createdAt")==90123 &&
            created("2024-02-29T00:00:00Z").at("date")=="2024-02-29" &&
            created("2024-02-29T00:00:00Z").at("createdAt").get<long long>()>0,"UTC pull creation time");
    for(auto value:{"","2023-02-29T00:00:00Z","2024-02-29T24:00:00Z","2024-02-29T01:00:00+08:00","202x-01-01T12:00:00Z"})
        require(created(value).at("createdAt")==-1,"unknown pull creation time");
    auto pr=render({{"op","pull"},{"repo","a/b"},{"number","9"}},Json::parse(R"({"head":{"sha":"abc"},"base":{},"state":"open"})"));
    bool found=false;
    for(const auto& row:pr.at("rows")) {
        if(!row.at("next").is_object() || row.at("next").at("op")!="actions")continue;
        found=endpoint(row.at("next"))=="/repos/a/b/actions/runs?head_sha=abc&per_page=30&page=1";
    }
    require(found,"PR workflow filter");
    auto canMerge=[](const std::string& viewed) {
        auto screen=render({{"op","pull"},{"repo","a/b"},{"number","9"},{"viewedHead",viewed}},
            Json::parse(R"({"head":{"sha":"abc"},"base":{},"state":"open"})"));
        for(auto& row:screen.at("rows"))
            if(row["next"].is_object() && row["next"].value("action","")=="merge")return true;
        return false;
    };
    require(!canMerge("") && !canMerge("old") && canMerge("abc"),"must view current PR changes");
    Json lineRequest={{"op","patch"},{"repo","a/b"},{"number","31"},{"sha",std::string(40,'a')},{"path","demo"}};
    auto patchLines=reviewLines(lineRequest,Json::parse(
        R"([{"filename":"demo","patch":"@@ -4,2 +9,2 @@ method\n same\n-deleted\n+added\n\\ No newline at end of file\n@@ -14,0 +20 @@\n+new"}])")).at("rows");
    require(patchLines.size()==4 && patchLines[0]["next"]["line"]==9 && patchLines[1]["next"]["line"]==5 &&
        patchLines[1]["next"]["side"]=="LEFT" && patchLines[2]["next"]["line"]==10 &&
        patchLines[3]["next"]["line"]==20,"unified diff coordinates");
    std::string longPatch="@@ -0,0 +1,61 @@\n";
    for(int i=0;i<61;++i)longPatch+="+value\n";
    auto files=Json::array({Json{{"filename","demo"},{"patch",longPatch}}});
    auto first=reviewLines(lineRequest,files).at("rows");
    auto second=reviewLines(first.back().at("next"),files).at("rows");
    require(first.size()==61 && first[59]["next"]["line"]==60 && second.size()==1 &&
        second[0]["next"]["line"]==61,"patch page boundary retains blob line");
    auto bad=[](Json request) {
        try {mutation(request);return false;}catch(const std::runtime_error&){return true;}
    };
    require(bad({{"action","createFile"},{"repo","a/b"},{"ref","main"},{"title","ok"},{"path","../file"}}),"reject path traversal");
    require(bad({{"action","editFile"},{"repo","a/b"},{"ref","main"},{"title","ok"},{"path","file"}}),"edit needs original SHA");
    require(bad({{"action","dispatch"},{"repo","a/b"},{"number","8"},{"title","main"},{"body","[]"}}),"workflow inputs must be an object");
    Json fileRequest={{"op","files"},{"path","test.txt"},{"repo","a/b"},{"ref","topic"}};
    auto preview=render(fileRequest,{{"encoding","base64"},{"size",3},{"content","eA0K"},{"sha",blobId("x\r\n")}});
    auto changeFile=preview.at("edit");
    changeFile.update({{"body","x\n"},{"title","message"}});
    require(bad(changeFile),"reject unchanged CRLF text");
    changeFile["body"]="y\n";
    auto writeFile=mutation(changeFile);
    require(writeFile.body["content"]=="eQ0K" && writeFile.body["sha"]==blobId("x\r\n") &&
        writeFile.body["branch"]=="topic","preserve CRLF and optimistic edit precondition");
    require(!render(fileRequest,{{"encoding","base64"},{"size",5},{"content","eA0KeQo="},
        {"sha",blobId("x\r\ny\n")}}).contains("edit"),"mixed line endings are read-only");
    auto workflowItems=render({{"op","workflows"},{"repo","a/b"},{"ref","test"}},
        Json::parse(R"({"workflows":[{"name":"run","state":"active","id":13},{"state":"disabled_manually"}]})")).at("rows");
    require(workflowItems[0]["next"]["ref"]=="test" && workflowItems[1]["next"].is_null(),"workflow dispatch choices");
    require(endpoint({{"op","inbox"},{"participating",true}})=="/notifications?participating=true&per_page=30&page=1","participation filter");
    auto notification=Json::parse(R"([{"id":"7","repository":{"full_name":"a/b"},"subject":{"url":"https://api.github.com/repos/a/b/pulls/9"}}])");
    auto inbox=render({{"op","inbox"}},notification).at("rows");
    require(inbox[1]["next"]["participating"]==true && inbox[3]["next"]["threads"]==Json::array({"7"}),"bulk read targets");
    auto onlyRead=notification;
    onlyRead[0]["unread"]=false;
    auto readRows=render({{"op","inbox"},{"all",true}},onlyRead).at("rows");
    require(readRows.size()==3 && !readRows[2]["next"].contains("thread"),"never batch already-read threads");
    auto target=inbox[2]["next"];
    require(endpoint(target)=="/repos/a/b/pulls/9","inbox PR target");
    auto issue=render(target,Json::parse(R"({"head":{"sha":"a"},"base":{},"state":"open"})"));
    require(mutation(issue["rows"][0]["next"]).path=="/notifications/threads/7","read thread");
    notification[0]["subject"]["url"]="https://example.test/repos/a/b/pulls/9";
    require(render({{"op","inbox"}},notification)["rows"][2]["next"]["op"]=="repo","external URL ignored");
    Json change={{"op","mutate"},{"action","reply"},{"repo","a/b"},{"number","9"},{"body","hello"}};
    require(mutation(change).path=="/repos/a/b/issues/9/comments","PR conversation");
    change["action"]="assign";
    require(mutation(change).body["assignees"][0]=="hello","additive assignment");
    change["action"]="rerun";
    require(mutation(change).path=="/repos/a/b/actions/runs/9/rerun","rerun");
    change["number"]="../10";
    try { mutation(change);require(false,"invalid run ID"); } catch(const std::runtime_error&) {}
    std::cout << "Core checks passed\n";
}
