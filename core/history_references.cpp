#include "completion.hpp"
#include "git_http.hpp"
#include "local.hpp"
#include "patch_text.hpp"
#include <curl/curl.h>
#include <memory>

namespace mygh {
namespace {
constexpr std::wstring_view slug=L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./";
constexpr std::wstring_view left=L" \r\n\t([{'\"（【，。：、；！？“‘　";
constexpr std::wstring_view right=L" \r\n\t)]}'\".,:;!?，。：、！？；）】”’　";
bool validRepo(const std::string& repo) {
    if(repo.empty() || repo.size()>140)return false;
    try {return githubRepository(repo)==repo;}
    catch(const std::runtime_error&){return false;}
}

// Parse only. No DNS, requests or redirects while reading untrusted Git text.
// The displayed authority and the parsed hostname must be exactly the same.
std::string previewHost(const std::string& url) {
    std::string_view host(url);
    host.remove_prefix(8); // literal https://
    host=host.substr(0,host.find_first_of("/?#"));
    constexpr std::string_view letters="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if(host.empty() || host.size()>253 || host.find('.')==host.npos ||
       host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")!=host.npos ||
       host.substr(host.rfind('.')+1).find_first_not_of(letters)!=host.npos)return {};
    for(size_t start=0;start<=host.size();) {
        auto end=host.find('.',start);
        auto label=host.substr(start,end-start);
        if(label.empty() || label.size()>63 || label.front()=='-' || label.back()=='-')return {};
        if(end==host.npos)break;
        start=end+1;
    }
    try {initializeNetwork();}catch(const std::runtime_error&){return {};}
    std::unique_ptr<CURLU,decltype(&curl_url_cleanup)> parsed(curl_url(),curl_url_cleanup);
    if(!parsed || curl_url_set(parsed.get(),CURLUPART_URL,url.c_str(),CURLU_DISALLOW_USER)!=CURLUE_OK)return {};
    char* raw=nullptr;
    if(curl_url_get(parsed.get(),CURLUPART_HOST,&raw,0)!=CURLUE_OK)return {};
    std::unique_ptr<char,decltype(&curl_free)> name(raw,curl_free);
    return host==name.get()?std::string(host):std::string{};
}

std::vector<HistoryReference> scan(std::wstring_view text,const std::string& repository,bool rich) {
    std::vector<HistoryReference> found;
    if(patch_text::hasBidiControl(text))return found;
    bool local=validRepo(repository);
    for(size_t pos=0;pos<text.size() && found.size()<128;) {
        auto i=pos++;
        bool boundary=!i || left.find(text[i-1])!=left.npos;
        if(rich && (boundary || (i && text[i-1]==L'<')) && text.substr(i).starts_with(L"https://")) {
            auto limit=text.find_first_of(L" \t\r\n<>\"‘’“”，。：、！？；（）【】　",i);
            pos=limit==text.npos?text.size():limit;
            if(pos-i>2048)continue;
            auto end=pos;
            constexpr std::wstring_view trailing=L".,;:!?']}";
            while(end>i && trailing.find(text[end-1])!=trailing.npos)--end;
            int depth=0;
            bool valid=true;
            for(auto j=i;j<end;++j) {
                auto c=text[j];
                if(c==L'(')++depth;
                if(c==L')' && --depth<0) {
                    // Do not turn an ambiguous path such as /abc)def into /abc.
                    if(text.substr(j,end-j).find_first_not_of(L')')!=text.npos)valid=false;
                    end=j;
                    break;
                }
                if(c<33 || c>126 || c==L'\\' || c==L'`'){valid=false;break;}
            }
            if(!valid || depth>0 || end<=i+8)continue;
            std::string url(text.begin()+i,text.begin()+end);
            auto host=previewHost(url);
            if(!host.empty())found.push_back({i,end,std::move(url),std::move(host)});
            continue;
        }
        if(rich && local && boundary && text[i]==L'@') {
            auto end=pos;
            while(end<text.size() && end-pos<40 && slug.find(text[end])!=slug.npos && text[end]!=L'.')++end;
            if(end<text.size() && right.find(text[end])==right.npos)continue;
            if(end+1<text.size() && text[end]==L'.' && slug.find(text[end+1])!=slug.npos)continue;
            if(!validGitHubLogin(text.substr(pos,end-pos)))continue;
            found.push_back({i,end,"https://github.com/"+std::string(text.begin()+pos,text.begin()+end),{}});
            pos=end;continue;
        }
        if(text[i]!=L'#' || pos==text.size() || text[pos]<L'1' || text[pos]>L'9')continue;
        auto end=pos;
        while(end<text.size() && text[end]>=L'0' && text[end]<=L'9')++end;
        if(end-pos>20 || (end<text.size() && right.find(text[end])==right.npos))continue;
        auto start=i;
        while(start && i-start<140 && slug.find(text[start-1])!=slug.npos)--start;
        if(start && left.find(text[start-1])==left.npos)continue;
        std::string repo;
        if(start==i) {
            if(!local)continue;
            repo=repository;
        } else {
            repo.assign(text.begin()+start,text.begin()+i);
            if(!validRepo(repo))continue;
        }
        std::string number(text.begin()+pos,text.begin()+end);
        found.push_back({start,end,"https://github.com/"+repo+"/issues/"+number,{}});
        pos=end;
    }
    return found;
}
}
std::vector<HistoryReference> historyReferences(std::wstring_view text,const std::string& repository) {
    return scan(text,repository,true);
}
std::vector<IssueReference> issueReferences(std::wstring_view text,const std::string& repository) {
    return scan(text,repository,false);
}
}
