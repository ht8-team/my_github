#include "../windows/preferences.hpp"
#include <iostream>
int main() {
    using namespace vault;
    const auto dir=fs::temp_directory_path()/("MyGitHub-check-"+std::to_string(GetCurrentProcessId()));
    if(!fs::create_directory(dir))return 1;
    struct Cleanup {
        fs::path dir;
        ~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}
    } cleanup{dir};
    auto settingsDir=dir/"options";
    prefs::Settings first;
    auto configured=first;
    configured.update("10",{"team/work","Fixture Alpha","a@example.invalid"});
    configured.update("20",{"main","Fixture Beta","b@example.invalid"});
    configured.update("0",{"offline"});
    configured.theme=prefs::night;configured.split=true;configured.tabs=8;configured.absolute=true;
    configured.save(settingsDir,first);
    auto restored=prefs::Settings::read(settingsDir);
    if(restored!=configured || restored.forAccount("0").branch!="offline" ||
       restored.forAccount("10").email!="a@example.invalid" || restored.forAccount("other").custom())return 11;
    try {first.save(settingsDir,first);return 12;}catch(const std::runtime_error&){}
    for(auto bad:{prefs::GitSettings{"-bad"},prefs::GitSettings{"main","X","x@"},prefs::GitSettings{"main","x\ny","a@b"}}) {
        try {configured.update("20",bad);return 13;}catch(const std::runtime_error&){}
    }
    std::ifstream data(settingsDir/"0.dpapi",std::ios::binary);
    std::string raw{std::istreambuf_iterator<char>(data),std::istreambuf_iterator<char>()};
    data.close();
    if(raw.empty() || raw.find("Fixture Alpha")!=raw.npos || raw.find("example.invalid")!=raw.npos)return 14;
    restored.update("10",{});
    restored.save(settingsDir,configured);
    if(prefs::Settings::read(settingsDir).forAccount("10").custom() ||
       prefs::Settings::read(settingsDir).forAccount("20").name!="Fixture Beta")return 15;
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
