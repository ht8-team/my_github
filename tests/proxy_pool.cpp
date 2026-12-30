#include "proxy_pool.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
using namespace mygh;
using namespace mygh::pool;

static void check(bool ok,int line) {
    if(!ok)throw std::runtime_error("proxy pool check failed at "+std::to_string(line));
}
int main(int argc,char** argv) {
    if(argc==2) {
        try {
            auto found=discover(std::stoi(argv[1]));
            for(auto& e:found)std::cout<<e.mode<<" "<<e.port<<"\n";
            return 0;
        } catch(const std::exception&){return 3;}
    }
    Json available=Json::array(),listeners=Json::array();
    auto add=[&](int id,int port,const char* protocol,const char* ip,const char* v6="") {
        available.push_back({{"source","multiPort"},{"indexId",id},{"listening",true},{"port",port},{"protocol",protocol}});
        listeners.push_back({{"indexId",id},{"listening",true},{"listenerPort",port},{"publicIPv4",ip},{"publicIPv6",v6}});
    };
    add(1,20001,"socks5","192.0.2.1");
    add(2,20002,"http","192.0.2.1");
    add(3,20003,"HTTP","not-an-ip");
    add(4,20004,"http","192.0.2.4","2001:db8::4");
    add(5,20005,"http","","2001:0DB8:0::4");
    add(6,20006,"socks5","","2001:db8::6");
    add(7,20007,"http","");available.back()["source"]="default";
    add(8,20008,"http","");available.back()["listening"]=false;
    add(9,20009,"http","");listeners.back()["listening"]=false;
    add(10,20010,"https","");
    add(11,20011,"http","");listeners.back()["listenerPort"]=20111;
    add(12,61234,"http","");
    add(13,65536,"http","");
    add(14,20014,"socks5","");available.back()["indexId"]="stale";
    auto list=[](const Json& rows){return Json{{"count",rows.size()},{"items",rows}};};
    Json mixed={{"source","multiPort"},{"indexId","node-a"},{"listening",true},{"port",61140},
        {"listenerPort",61140},{"http","http://127.0.0.1:61140"},{"socks5","socks5://127.0.0.1:61140"},
        {"publicIPv4","192.0.2.1"},{"remotePort",443},{"lastConnectivityOk",false}};
    auto snapshot=[&] {return decode(list(Json::array({mixed})),nullptr,62345);};
    check(snapshot().size()==2 && snapshot().back().port==61140 && snapshot().front().ipv4=="192.0.2.1",__LINE__);
    auto dual=allocate(snapshot(),{{},{"","socks5",0},{}});
    check(dual.size()==3 && dual[0].mode=="http" && dual[1].mode=="socks5" && dual[2].mode=="http",__LINE__);
    mixed["http"]="127.0.0.1:61140";mixed["socks5"]="127.0.0.1:61140";
    auto bare=snapshot();
    check(bare.size()==2 && bare[0].mode=="http" && bare[1].mode=="socks5" &&
          bare[0].port==61140 && bare[1].port==61140,__LINE__);
    mixed["http"]="http://example.invalid:61140";mixed["socks5"]="socks5://127.0.0.1:61234";
    check(snapshot().empty(),__LINE__);
    mixed["socks5"]=true;check(snapshot().size()==1,__LINE__);
    mixed["port"]=62345;mixed["listenerPort"]=62345;check(snapshot().empty(),__LINE__);
    auto pool=decode(list(available),list(listeners));
    check(pool.size()==6 && pool[2].ipv4.empty() && pool[3].ipv6==pool[4].ipv6,__LINE__);
    pool.push_back({"4","socks5",20004,"192.0.2.4","2001:db8::4"});
    auto fresh=[&](size_t n,std::set<int> used={},bool unique=true) {
        auto plan=allocate(pool,std::vector<Binding>(n),used,unique);
        std::vector<int> ports;
        for(auto& e:plan)ports.push_back(e.port);
        return ports;
    };
    check(fresh(8,{20001})==std::vector<int>{20004,20006,20002,20003,20005,20001,20004,20006},__LINE__);
    check(fresh(4,{20001},false)==std::vector<int>{20002,20003,20004,20005},__LINE__);
    check(fresh(0).empty() && allocate({},{{}}).empty(),__LINE__);
    auto many=allocate({pool.front()},std::vector<Binding>(500),{20001});
    check(many.size()==500 && many.front()==many.back(),__LINE__);
    auto old=binding(route(pool.back()));old.port=20333;
    std::reverse(pool.begin(),pool.end());
    auto plan=allocate(pool,{{},old,{"missing","http",20334}},{20001});
    check(plan.size()==3 && plan[0].port==20006 && plan[1].port==20004 &&
          plan[1].mode=="socks5" && plan[2].port==20002,__LINE__);
    auto profile=route(plan[1]);
    check(!profile.contains("publicIPv6") && profile.at("host")=="127.0.0.1",__LINE__);
    profile["user"]="manual";check(binding(profile).id.empty(),__LINE__);
    profile["host"]="remote.invalid";check(!binding(profile).port,__LINE__);
    bool failed=false;
    try {decode(Json{{"count",1},{"items",Json::array()}},list(listeners));}
    catch(const std::runtime_error&){failed=true;}
    check(failed,__LINE__);
    std::cout<<"PASS proxy pool: availability, IPv4/IPv6, stability, fallback and reuse\n";
}
