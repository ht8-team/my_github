#include "../windows/preferences.hpp"
#include "../windows/membership.hpp"
#include <iostream>
#include "backup.hpp"
int main(int argc,char** argv) {
    using namespace vault;
    const auto dir=fs::temp_directory_path()/("MyGitHub-check-"+std::to_string(GetCurrentProcessId()));
    if(!fs::create_directory(dir))return 1;
    struct Cleanup {
        fs::path dir;
        ~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}
    } cleanup{dir};
    auto local=dir/"MyGitHub.data",legacyFolder=dir/"legacy";
    if(chooseBase(dir/"missing"/"test",legacyFolder)!=legacyFolder)return 40;
    fs::create_directory(legacyFolder);
    if(chooseBase(local,legacyFolder)!=legacyFolder || fs::exists(local))return 41;
    if(chooseBase(local,dir/"none")!=local || !fs::is_directory(local) || chooseBase(local,legacyFolder)!=local)return 42;
    save({{"id","12"},{"login","test"},{"token","synthetic"}},local/"accounts");
    rememberSelection("12",local/"session");
    auto reopened=chooseBase(local,legacyFolder);
    auto profiles=load(reopened/"accounts");
    if(initialAccount(profiles,reopened/"session")!=0 || profiles[0].at("token")!="synthetic")return 43;
    if(argc==2 && std::string(argv[1])=="--migration-sample") {
        // Only this temporary synthetic vault is used. No user profile or real service.
        auto sample=dir/"sample";
        save({{"id","701"},{"login","fixture-desktop"},{"token","synthetic-only"},{"mode","socks5"},
              {"host","proxy.example.invalid"},{"port",1080},{"group","研发"},{"note","桌面 → 手机"}},sample);
        save({{"id","702"},{"login","fixture-second"},{"token","other-fixture"},{"mode","http"},
              {"host","other.example.invalid"},{"port",8080}},sample);
        auto saved=load(sample);
        if(saved.size()!=2)return 44;
        auto bytes=mygh::makeBackup(saved,"示例-移行-7");
        std::ofstream out("windows-sample.zip",std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        out.close();
        return out?0:45;
    }
    auto storage=dir/"local-repositories";
    using Library=repositories::Library;
    std::string legacy="D:\\Code\\legacy";
    save({{"id","10"},{"paths",Json::array({legacy})},{"owners",{{legacy,"octo"}}}},storage);
    auto before=Library::read(storage,"10");
    if(before.recent!=before.paths || before.owners.at(legacy)!="octo" || !Library::read(storage,"20").paths.empty())return 31;
    if(!before.locations.empty())return 110;
    auto previous=before.encode("30");previous.erase("locations");previous.erase("pinned");save(previous,storage);
    if(Library::read(storage,"30")!=before)return 111;
    auto history=Library::update(storage,"30",[](Library& list) {
        for(int i=0;i<7;++i)list.remember("D:\\Project"+std::to_string(i)+"\\repo",Json::object(),true);
        list.remember("d:/PROJECT4/另一个",Json::object(),true);
        list.remember("D:\\NotCreated\\opened",Json::object());
        list.rememberLocation("\\\\server\\share\\repo");
        list.rememberLocation("relative\\checkout");
    });
    if(history.locations!=std::vector<std::string>{"d:\\PROJECT4","D:\\Project6","D:\\Project5","D:\\Project3","D:\\Project2"} ||
       Library::read(storage,"30")!=history || !Library::read(storage,"10").locations.empty())return 112;
    for(auto invalid:{"D:\\Project6","relative","\\\\server\\share","D:\\bad\npath","D:\\foo\\..\\bar"}) {
        auto record=history.encode("30");
        record["locations"]=Json::array({"d:\\project6",invalid});
        save(record,storage);
        try {Library::read(storage,"30");return 113;}catch(const std::runtime_error&){}
    }
    save(previous,storage);
    auto many=Library::update(storage,"10",[&](Library& list) {
        list.aliases[legacy]="桌面客户端";
        for(int i=0;i<15;++i)list.remember("D:\\Code\\repo-"+std::to_string(i),{{"repo","org/demo"}});
    });
    if(many.paths.size()!=16 || many.recent.size()!=10 || many.recent.front()!="D:\\Code\\repo-14" ||
       many.aliases.at(legacy)!="桌面客户端" || Library::read(storage,"10")!=many)return 32;
    {
        const std::string peer="D:\\Code\\repo-3",moved="C:\\Projects\\备用",other="C:\\Projects\\legacy";
        auto pinned=Library::update(storage,"52",[&](Library& list) {
            list=many;list.setPinned(legacy,true);list.setPinned(peer,true);list.setPinned(legacy,true);
            list.movePin(legacy,1);
        });
        if(pinned.pinned!=std::vector<std::string>{peer,legacy} || pinned.recent!=many.recent ||
           Library::read(storage,"52")!=pinned || !Library::read(storage,"10").pinned.empty())return 130;
        auto update=[&](auto change) {return Library::update(storage,"52",change);};
        auto shifted=update([&](Library& list) {
            list.movePin(legacy,-1);list.relocate(legacy,moved,{{"repo","octo/legacy"}});
            list.reclone(moved,other,"octo/legacy",{{"repo","octo/legacy"}});
            list.renameCheckout(other,legacy);
        });
        if(shifted.pinned!=std::vector<std::string>{legacy,peer} || Library::read(storage,"52")!=shifted)return 131;
        Json receipt={{"id","pin-1"},{"tree",{{"common","D:\\Code\\.git"},{"path",peer}}},{"state",Json::object()}};
        update([&](Library& list){list.prepareRemoval(peer,receipt);});
        auto archived=update([&](Library& list){list.finishRemoval(receipt,false);});
        if(archived.isPinned(peer) || archived.contains(peer))return 132;
        auto back=update([&](Library& list){list.finishRemoval(receipt,true);});
        if(back.pinned!=shifted.pinned || Library::read(storage,"52")!=back)return 133;
        try {update([&](Library& list){list.setPinned(moved,true);});return 134;}catch(const std::runtime_error&){}
        try {update([&](Library& list){list.movePin(legacy,2);});return 135;}catch(const std::runtime_error&){}
        if(Library::read(storage,"52")!=back)return 136;
        auto cleared=update([&](Library& list){list.setPinned(legacy,false);list.forget(peer);});
        if(!cleared.pinned.empty() || !cleared.contains(legacy) || Library::read(storage,"52")!=cleared)return 137;
        for(auto invalid:{Json::array({legacy,legacy}),Json::array({moved})}) {
            auto record=many.encode("53");record["pinned"]=invalid;save(record,storage);
            try {Library::read(storage,"53");return 138;}catch(const std::runtime_error&){}
        }
    }
    auto moved=Library::update(storage,"10",[&](Library& list) {
        list.relocate(legacy,"D:\\Code\\new",{{"repo","octo/legacy"}});
        list.recent.clear();
    });
    if(!moved.recent.empty() || moved.paths.size()!=16 || moved.contains(legacy) ||
       moved.aliases.at("D:\\Code\\new")!="桌面客户端" || moved.origins.at("D:\\Code\\new")!="octo/legacy")return 33;
    try {
        Library::update(storage,"10",[](Library& list){list.relocate("D:\\Code\\new","D:\\Code\\repo-1",{});});
        return 34;
    }catch(const std::runtime_error&){}
    if(Library::read(storage,"10")!=moved)return 35;
    auto dropped=Library::update(storage,"51",[](Library& list) {
        list.remember("D:\\Code\\main",{{"repo","org/main"}});
        list.aliases["D:\\Code\\main"]="我的仓库";
        list.addUnopened("D:\\Code\\另一个",{{"repo","org/other"}});
    });
    if(dropped.recent!=std::vector<std::string>{"D:\\Code\\main"} ||
       dropped.origins.at("D:\\Code\\另一个")!="org/other" || Library::read(storage,"51")!=dropped)return 114;
    try {
        Library::update(storage,"51",[](Library& list) {
            list.addUnopened("D:\\Code\\third",Json::object());
            list.addUnopened("d:\\CODE\\MAIN",Json::object());
        });
        return 115;
    } catch(const std::runtime_error&) {}
    if(Library::read(storage,"51")!=dropped || Library::read(storage,"10")!=moved)return 116;
    repositories::Membership membership;
    membership.load(storage,"51","10",dropped.paths.front());
    if(!membership.rows.front().locked() || membership.rows.at(1).locked())return 117;
    membership.rows.front().chosen=false;
    try {membership.save(storage,{});return 118;}catch(const std::runtime_error&){}
    membership.rows.front().chosen=true;
    membership.rows.at(2).chosen=true;
    try {membership.save(storage,{});return 119;}catch(const std::runtime_error&){}
    membership.source.aliases.clear();
    try {membership.save(storage,membership.additions());return 120;}catch(const std::runtime_error&){}
    if(Library::read(storage,"51")!=dropped || Library::read(storage,"10")!=moved)return 121;
    Json parent={{"id","200"},{"originId","100"},{"repo","studio/app"},{"branch","release/next"}};
    auto source=std::string("D:\\Code\\new");
    auto forked=Library::update(storage,"10",[&](Library& list){list.setParent(source,"octo/legacy",nullptr,parent);});
    auto reopenedFork=Library::read(storage,"10");
    if(forked!=reopenedFork || reopenedFork.target(source,"octo/legacy")!="studio/app" ||
       reopenedFork.target(source,"other/repo")!="other/repo" ||
       Library::read(storage,"20").target(source,"octo/legacy")!="octo/legacy")return 70;
    {
        auto destination=std::string("D:\\Code\\侧栏预览");
        auto renamed=Library::update(storage,"10",[&](Library& list){
            list.recent={std::string("D:\\Code\\repo-2"),source};
            list.renameCheckout(source,destination);
        });
        if(renamed!=Library::read(storage,"10") || renamed.contains(source) || renamed.recent.at(1)!=destination ||
           renamed.target(destination,"octo/legacy")!="studio/app" || renamed.aliases.at(destination)!="桌面客户端" ||
           renamed.owners.at(destination)!="octo" || Library::read(storage,"20").contains(destination))return 76;
        try {renamed.renameCheckout(destination,renamed.recent.front());return 77;}catch(const std::runtime_error&){}
        auto recovered=Library::update(storage,"10",[&](Library& list){list.renameCheckout(destination,source);list.recent.clear();});
        if(recovered!=forked)return 78;
    }
    {
        Json receipt={{"id","123-456"},{"tree",{{"common","D:\\Code\\main\\.git"},{"path",source}}},{"state",Json::object()}};
        Library::update(storage,"10",[&](Library& list){list.prepareRemoval(source,receipt);});
        auto archived=Library::update(storage,"10",[&](Library& list){list.finishRemoval(receipt,false);});
        if(archived.contains(source) || archived.removedTrees.size()!=1 || Library::read(storage,"10")!=archived ||
           !Library::read(storage,"20").removedTrees.empty())return 79;
        auto back=Library::update(storage,"10",[&](Library& list){list.finishRemoval(receipt,true);});
        if(back!=forked || Library::read(storage,"10")!=forked)return 80;
    }
    try {forked.setParent(source,"octo/legacy",nullptr,nullptr);return 71;}catch(const std::runtime_error&){}
    for(const auto& invalid:{Json(nullptr),Json{{"repo",17}},Json{{"repo","not-a-repository"}}}) {
        try {forked.relocate(source,legacy,invalid);return 74;}catch(const std::runtime_error&){}
        if(forked!=reopenedFork)return 75;
    }
    forked.remember(source,{{"repo","octo/legacy"}});
    forked.relocate(source,legacy,{{"repo","octo/legacy"}});
    if(forked.parent(legacy,"octo/legacy")!=parent || forked.parents.contains(source))return 72;
    forked.remember(legacy,{{"repo","other/repo"}});
    if(!forked.parents.empty())return 73;
    Json reference={{"path",source},{"directory",{1,2,3}},{"admin",{1,2,4}}};
    {
        auto original=Library::update(storage,"40",[&](Library& list){
            list=reopenedFork;
            list.setAutomatic(source,"octo/legacy",reference,true);
            list.setPushAfterCommit(source,"octo/legacy",reference,true);
        });
        for(auto target:{std::string("d:/CODE/REPO-1"),legacy}) {
            try {
                Library::update(storage,"40",[&](Library& list){
                    list.reclone(source,target,"octo/legacy",{{"repo",target==legacy?"other/repo":"octo/legacy"}});
                });
                return 118;
            }catch(const std::runtime_error&){}
            if(Library::read(storage,"40")!=original)return 119;
        }
        auto recovered=Library::update(storage,"40",[&](Library& list){
            list.reclone(source,source,"octo/legacy",{{"repo","octo/legacy"}});
        });
        if(!recovered.fetchCheckouts.empty() || !recovered.pushCheckouts.empty() ||
           recovered.aliases.at(source)!="桌面客户端" || recovered.parent(source,"octo/legacy")!=parent)return 120;
        recovered=Library::update(storage,"40",[&](Library& list){
            list.reclone(source,legacy,"octo/legacy",{{"repo","octo/legacy"}});
        });
        if(recovered.contains(source) || !recovered.lastOpened(legacy) || recovered.aliases.at(legacy)!="桌面客户端" ||
           recovered.parent(legacy,"octo/legacy")!=parent || Library::read(storage,"40")!=recovered ||
           Library::read(storage,"10")!=reopenedFork)return 121;
    }
    auto timed=Library::update(storage,"10",[&](Library& list){list.setAutomatic(source,"octo/legacy",reference,true);});
    if(!Library::read(storage,"10").automatic(source,"octo/legacy",reference) ||
       Library::read(storage,"20").automatic(source,"octo/legacy",reference) ||
       timed.automatic(source,"other/repo",reference))return 101;
    auto replacement=reference;replacement["admin"]={1,2,5};
    if(timed.automatic(source,"octo/legacy",replacement))return 102;
    {
        const std::string first(40,'1'),second(40,'2');
        auto write=[&](const std::string& target) {
            return Library::update(storage,"10",[&](Library& list){
                list.rememberTag(source,"octo/legacy",reference,{{"name","release/v1"},{"target",target}});
            });
        };
        auto marked=write(first);
        if(Library::read(storage,"10")!=marked || marked.pendingTags(source,"octo/legacy",reference)!=Json{{"release/v1",first}} ||
           !Library::read(storage,"20").pendingTags(source,"octo/legacy",reference).empty() ||
           !marked.pendingTags(source,"octo/legacy",replacement).empty() ||
           !marked.pendingTags(source,"other/project",reference).empty())return 122;
        auto newer=write(second);
        auto clear=[&](const std::string& object) {
            return Library::update(storage,"10",[&](Library& list){
                list.forgetTags(source,"octo/legacy",reference,{{"release/v1",object}});
            });
        };
        if(clear(first)!=newer || clear(second)!=timed || Library::read(storage,"10")!=timed)return 123;
        for(int change=0;change<4;++change) {
            auto copy=marked;
            if(change==0)copy.renameCheckout(source,legacy);
            if(change==1)copy.forget(source);
            if(change==2)copy.updateOrigin(source,"other/project");
            if(change==3)copy.reclone(source,source,"octo/legacy",{{"repo","octo/legacy"}});
            if(!copy.pendingTagRecords.empty())return 124;
        }
        std::cout<<"PASS encrypted pending tags and stale object isolation"<<std::endl;
    }
    auto renamed=timed;renamed.renameCheckout(source,legacy);
    if(!renamed.fetchCheckouts.empty())return 103;
    timed.remember(source,{{"repo","other/repo"}});
    if(!timed.fetchCheckouts.empty())return 104;
    auto off=Library::update(storage,"10",[&](Library& list){list.setAutomatic(source,"octo/legacy",reference,false);});
    if(!off.fetchCheckouts.empty() || Library::read(storage,"10")!=off)return 105;
    auto push=Library::update(storage,"10",[&](Library& list){list.setPushAfterCommit(source,"octo/legacy",reference,true);});
    if(!Library::read(storage,"10").pushAfterCommit(source,"octo/legacy",reference) ||
       Library::read(storage,"20").pushAfterCommit(source,"octo/legacy",reference) ||
       push.pushAfterCommit(source,"other/repo",reference) || push.pushAfterCommit(source,"octo/legacy",replacement) ||
       push.automatic(source,"octo/legacy",reference))return 106;
    auto movedPush=push;movedPush.renameCheckout(source,legacy);
    if(!movedPush.pushCheckouts.empty())return 107;
    push.remember(source,{{"repo","other/repo"}});
    if(!push.pushCheckouts.empty())return 108;
    if(Library::update(storage,"10",[&](Library& list){list.setPushAfterCommit(source,"octo/legacy",reference,false);})!=off)return 109;
    auto clean=Library::update(storage,"10",[](Library& list){list.forget("D:\\Code\\new");});
    if(!clean.parents.empty() || clean.paths.size()!=15 || !clean.aliases.empty() || clean.owners.size()!=15 || clean.origins.size()!=15)return 36;
    std::ofstream(storage/"10.dpapi",std::ios::trunc)<<"damaged";
    try {Library::update(storage,"10",[](Library& list){list.paths.clear();});return 37;}
    catch(const std::runtime_error&){}
    auto second=Library::update(storage,"20",[&](Library& list){list.remember(legacy,Json::object());});
    if(second.paths.size()!=1 || !second.aliases.empty() || fs::file_size(storage/"10.dpapi")!=7)return 38;
    auto settingsDir=dir/"options";
    prefs::Settings first;
    auto prior=first.encode();prior.erase("refreshOnFocus");prior.erase("reopenRepository");prior.erase("zoom");prior.erase("textSize");prior.erase("style");prior.erase("editor");prior.erase("commandPrompt");
    for(auto key:{"commitSpelling","highlightCode","repositoryIndicators","underlineLinks","showDiffCheckMarks","hideChanges","hideHistory","hideStash","hidePull","dateFormat","timeFormat","numberFormat"})prior.erase(key);
    save(prior,settingsDir);
    if(prefs::Settings::read(settingsDir)!=first)return 39;
    prior["identities"]["10"]={{"branch","main"},{"name",""},{"email",""},{"switchPolicy","unknown"}};
    prior["identities"]["20"]={{"branch","main"},{"name",""},{"email",""},{"switchPolicy",true},{"warnLongSummary",1}};
    prior["zoom"]=126;prior["textSize"]=1000;prior["dateFormat"]="unknown";prior["timeFormat"]=false;prior["numberFormat"]=nullptr;
    save(prior,settingsDir);
    if(prefs::Settings::read(settingsDir)!=first)return 40;
    prior["identities"]["10"]["dictionary"]=Json::array({"teamword","teamword","BAD","url.test",false,nullptr});
    save(prior,settingsDir);
    auto cleaned=prefs::Settings::read(settingsDir);
    if(cleaned.dictionary("10")!=mygh::spelling::Dictionary{"teamword"} ||
        !cleaned.dictionary("20").empty() || !cleaned.dictionary("0").empty())return 125;
    cleaned.update("10",{});
    if(cleaned!=first)return 126;
    prior["identities"]["10"].erase("dictionary");
    save(prior,settingsDir);
    auto configured=first;
    configured.editor="D:\\开发工具\\Editor.exe";configured.commandPrompt=true;
    configured.update("10",{"team/work","Fixture Alpha","a@example.invalid"});
    configured.update("20",{"main","Fixture Beta","b@example.invalid"});
    configured.update("0",{"offline"});
    auto promptProfile=configured.forAccount("10");
    promptProfile.switchPolicy=prefs::SwitchPolicy::bring;
    promptProfile.warnLongSummary=false;
    promptProfile.dictionary={"mygithub","privatevocabulary"};
    configured.update("10",promptProfile);
    promptProfile=configured.forAccount("20");
    promptProfile.switchPolicy=prefs::SwitchPolicy::leave;
    configured.update("20",promptProfile);
    configured.underlineLinks=false;configured.showDiffCheckMarks=false;
    configured.repositoryIndicators=false;configured.highlightCode=false;
    configured.commitSpelling=false;
    configured.refreshOnFocus=false;
    configured.reopenRepository=false;
    configured.zoom=150;configured.textSize=14;configured.style=10;configured.theme=prefs::night;configured.split=true;configured.tabs=8;configured.absolute=true;
    configured.formats={"dd.MM.yy","h:mm:ss aaa","# ##0,0"};
    configured.hideSpace={true,false,false,true};
    configured.save(settingsDir,first);
    auto restored=prefs::Settings::read(settingsDir);
    if(restored.warnLongSummary("10") || !restored.warnLongSummary("20") ||
       restored.forAccount("0").switchPolicy!=prefs::SwitchPolicy::ask)return 110;
    if(restored!=configured || restored.forAccount("0").branch!="offline" ||
       restored.forAccount("10").email!="a@example.invalid" || restored.forAccount("other").custom())return 11;
    try {first.save(settingsDir,first);return 12;}catch(const std::runtime_error&){}
    for(auto bad:{prefs::GitSettings{"-bad"},prefs::GitSettings{"main","X","x@"},prefs::GitSettings{"main","x\ny","a@b"}}) {
        try {configured.update("20",bad);return 13;}catch(const std::runtime_error&){}
    }
    std::ifstream data(settingsDir/"0.dpapi",std::ios::binary);
    std::string raw{std::istreambuf_iterator<char>(data),std::istreambuf_iterator<char>()};
    data.close();
    if(raw.empty() || raw.find("Fixture Alpha")!=raw.npos || raw.find("example.invalid")!=raw.npos ||
       raw.find("privatevocabulary")!=raw.npos || !restored.dictionary("20").empty())return 14;
    restored.update("10",{});
    restored.save(settingsDir,configured);
    if(prefs::Settings::read(settingsDir).forAccount("10").custom() ||
       prefs::Settings::read(settingsDir).forAccount("20").name!="Fixture Beta" ||
       !prefs::Settings::read(settingsDir).dictionary("10").empty())return 15;
    std::cout<<"PASS encrypted commit dictionary, account separation and removal"<<std::endl;
    std::ofstream(settingsDir/"0.dpapi",std::ios::trunc)<<"invalid";
    try {first.save(settingsDir,first);return 16;}catch(const std::runtime_error&){}
    std::string untouched;
    std::ifstream(settingsDir/"0.dpapi")>>untouched;
    if(untouched!="invalid")return 17;
    Json alice={{"id","10"},{"login","alice"},{"token","fixture"}};
    Json bob={{"id","20"},{"login","bob"},{"token","demo"}};
    auto selection=dir/"session";
    if(initialAccount({alice,bob},selection)!=-1 || initialAccount({alice},selection)!=0)return 6;
    rememberSelection("20",selection);
    if(initialAccount({bob,alice},selection)!=0 || initialAccount({alice,bob},selection)!=1 ||
       initialAccount({alice},selection)!=-1)return 7;
    auto state=load(selection);
    if(state.size()!=1 || state[0]!=Json{{"id","0"},{"active","20"}})return 8;
    Json checkout={{"path",legacy},{"directory",Json::array({1,2,3})},{"admin",Json::array({1,2,4})}};
    rememberSelection("20",selection,checkout);
    if(initialSession({alice,bob},selection)!=Session{1,checkout} || initialSession({bob},selection)!=Session{0,checkout} ||
       initialSession({alice},selection)!=Session{} || initialSession({},selection)!=Session{})return 81;
    rememberSelection("",selection,checkout);
    if(initialSession({alice},selection)!=Session{-1,checkout} || initialSession({},selection)!=Session{-1,checkout})return 82;
    save({{"id","0"},{"active","10"},{"checkout",{{"path",true}}}},selection);
    if(initialSession({alice},selection)!=Session{0})return 83;
    Library opened;
    opened.remember(legacy,Json::object());
    if(!opened.lastOpened(legacy))return 84;
    opened.remember(source,Json::object());
    if(opened.lastOpened(legacy) || !opened.lastOpened(source))return 85;
    opened.recent.clear();
    if(opened.lastOpened(source))return 86;
    rememberSelection("",selection);
    if(initialAccount({alice},selection)!=-1)return 9;
    std::ofstream(selection/"0.dpapi",std::ios::binary|std::ios::trunc)<<"invalid";
    if(initialAccount({bob},selection)!=-1)return 10;
    save(alice,dir);
    save(bob,dir);
    std::ofstream(file(bob,dir),std::ios::binary|std::ios::trunc)<<"damaged";
    auto records=load(dir);
    if(records.size()!=1 || records.front()!=alice || unavailable.size()!=1)return 2;
    Json templateData={{"id","20"},{"mode","http"},{"name","demo"},{"host","localhost"},{"port",8080}};
    save(templateData,dir/"routes");
    std::vector<fs::path> failures;
    auto library=load(dir/"routes",failures);
    if(library.size()!=1 || library[0]!=templateData || unavailable.size()!=1)return 5;
    save(bob,dir);
    if(load(dir).size()!=2 || !unavailable.empty())return 3;
    for(const auto& entry:fs::directory_iterator(dir)) {
        if(entry.path().filename().string().starts_with("20.dpapi.unreadable.")) {
            std::string original;
            std::ifstream(entry.path())>>original;
            if(original=="damaged")return 0;
        }
    }
    return 4;
}
