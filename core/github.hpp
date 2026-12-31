#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <cstdio>
#include <atomic>

namespace mygh {
using Json = nlohmann::json;
// Profiles are passed by value from a platform vault. No global active account.
Json execute(const Json& profile, const Json& request, const std::string& caFile = {});
std::string pullHead(const Json& request);
bool sameRepo(const std::string& a,const std::string& b);
Json checkQuery(const Json& request);
Json checkResults(const Json& request,const Json& response);
Json markdown(const std::string& source);
Json download(const Json& profile,const Json& asset,FILE* destination,const std::string& caFile={},const std::atomic_bool* cancel=nullptr);
// Accept owner/repo or a GitHub HTTPS URL. Never accept embedded credentials.
std::string githubRepository(std::string input);
std::string snapshotUrl(const std::string& repository,const std::string& sha,const std::string& gitPath);
std::string snapshotLines(const std::string& repository,const std::string& sha,const std::string& gitPath,int first,int last);
std::string blobId(const std::string& contents);
std::string encode(const std::string& text);
Json reviewLines(const Json& request,const Json& files);
Json render(const Json& request, const Json& response);
void checkClient(const std::string& id);
struct AuthorizationTarget { std::string url, clientId; };
AuthorizationTarget authorizationTarget(const std::string& link, const std::string& login);
inline std::string authorizationUrl(const std::string& link, const std::string& login) {
    return authorizationTarget(link,login).url;
}
Json deviceResult(const Json& data, bool start, int interval);
struct WriteRequest { std::string method, path; Json body; };
WriteRequest mutation(const Json& request);
std::string endpoint(const Json& request);
}
