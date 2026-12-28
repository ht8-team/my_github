#include "fork.hpp"
#include "git_http.hpp"
#include <iostream>
using namespace mygh;
int main() {
    Json raw={{"id",123},{"full_name","Me/notes"},{"fork",true},
        {"parent",{{"id",987},{"full_name","studio/desktop-notes"},{"default_branch","release/v2"},
                   {"clone_url","https://invalid.example/untrusted"}}}};
    auto target=forkParent("me/notes",raw);
    if(target!=Json{{"id","987"},{"originId","123"},{"repo","studio/desktop-notes"},{"branch","release/v2"}})return 1;
    if(parentPullUrl("me/notes",target,"fix/#42")!=
       "https://github.com/me/notes/pull/new/studio:desktop-notes:release%2Fv2...me:notes:fix%2F%2342")return 2;
    auto rejects=[](auto operation) {
        try {operation();return false;}catch(const std::exception&) {return true;}
    };
    if(!rejects([&]{forkParent("other/notes",raw);}))return 3;
    for(auto name:{"me/notes","ME/NOTES","https://github.com/a/b","a/b.git","x/y?z","x/.."}) {
        auto bad=raw;bad["parent"]["full_name"]=name;
        if(!rejects([&]{forkParent("me/notes",bad);}))return 4;
    }
    for(auto branch:{"","bad name","-flag","a..b","branch:main","HEAD"}) {
        auto bad=raw;bad["parent"]["default_branch"]=branch;
        if(!rejects([&]{forkParent("me/notes",bad);}))return 5;
    }
    for(auto id:{Json(0),Json(-1),Json(123),Json("987"),Json(nullptr),Json(2.5)}) {
        auto bad=raw;bad["parent"]["id"]=id;
        if(!rejects([&]{forkParent("me/notes",bad);}))return 6;
    }
    raw.erase("parent");
    if(!rejects([&]{forkParent("me/notes",raw);}))return 7;
    raw["fork"]=false;
    if(!forkParent("me/notes",raw).is_null())return 8;
    Json input={{"number","42"},{"repo","me/notes"}};
    if(pullCacheRef(input)!="refs/mygithub/pulls/42")return 9;
    input["parent"]=target;
    if(pullCacheRef(input)!="refs/mygithub/pulls/parents/123-987/42")return 10;
    input["parent"]["id"]="../12";
    if(!rejects([&]{pullCacheRef(input);}))return 11;
}
