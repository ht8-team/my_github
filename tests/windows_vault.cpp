#include "../windows/vault.hpp"
#include <iostream>
int main() {
    using namespace vault;
    const auto dir=fs::temp_directory_path()/("MyGitHub-check-"+std::to_string(GetCurrentProcessId()));
    if(!fs::create_directory(dir))return 1;
    struct Cleanup {
        fs::path dir;
        ~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}
    } cleanup{dir};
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
