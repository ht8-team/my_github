// GitHub's LFS Batch API and basic download adapter. Included by lfs_stage.cpp
// so cache paths and publication use the same checks as local LFS operations.
namespace {
struct LfsSink {
    Transfer& transfer;
    uint64_t limit,received=0;
    File* file=nullptr;
    std::string response;
    static size_t write(char* data,size_t size,size_t count,void* payload) noexcept {
        auto& sink=*static_cast<LfsSink*>(payload);
        if(sink.transfer.cancel || !size || count>(sink.limit-sink.received)/size)return 0;
        size_t n=size*count;
        if(sink.file) {
            DWORD written=0;
            if(n>MAXDWORD || !WriteFile(sink.file->h,data,DWORD(n),&written,nullptr) || written!=n)return 0;
            sink.transfer.bytes+=n;
        } else {
            try {sink.response.append(data,n);}catch(...){return 0;}
        }
        sink.received+=n;
        return n;
    }
    static int cancelled(void* payload,curl_off_t,curl_off_t,curl_off_t,curl_off_t) {
        return static_cast<Transfer*>(payload)->cancel?1:0;
    }
};
struct LfsSource {
    Transfer& transfer;
    File& file;
    uint64_t remaining;
    static size_t read(char* dst,size_t size,size_t count,void* payload) noexcept {
        auto& source=*static_cast<LfsSource*>(payload);
        if(source.transfer.cancel)return CURL_READFUNC_ABORT;
        if(!source.remaining)return 0;
        DWORD got=0;
        auto limit=std::min<uint64_t>(source.remaining,std::min<uint64_t>(size*count,256*1024));
        if(!ReadFile(source.file.h,dst,DWORD(limit),&got,nullptr) || !got)return CURL_READFUNC_ABORT;
        source.remaining-=got;
        source.transfer.lfsBytes+=got;
        return got;
    }
};
enum class LfsMethod {batch,download,upload,verify};
void lfsRequest(GitHttp& http,const std::string& url,LfsSink& sink,const std::string& body,
                LfsMethod method,const Json& headers=Json::object(),LfsSource* source=nullptr) {
    // Separate handles prevent cookies and GitHub credentials following an
    // action to storage. Only the Batch POST receives the account token.
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> easy(curl_easy_init(),curl_easy_cleanup);
    auto c=easy.get();
    require(c!=nullptr,"无法初始化 LFS 传输");
    auto set=[&](CURLoption key,auto value){
        require(curl_easy_setopt(c,key,value)==CURLE_OK,"无法配置 LFS 传输");
    };
    configureProxy(c,http.profile);
    set(CURLOPT_URL,url.c_str());set(CURLOPT_FOLLOWLOCATION,0L);
    set(CURLOPT_NETRC,long(CURL_NETRC_IGNORED));set(CURLOPT_NOSIGNAL,1L);
    set(CURLOPT_SSL_VERIFYPEER,1L);set(CURLOPT_SSL_VERIFYHOST,2L);
    if(!http.caFile.empty())set(CURLOPT_CAINFO,http.caFile.c_str());
    set(CURLOPT_CONNECTTIMEOUT,12L);set(CURLOPT_LOW_SPEED_LIMIT,1L);set(CURLOPT_LOW_SPEED_TIME,45L);
    set(CURLOPT_TIMEOUT,body.empty()?3600L:60L);
    set(CURLOPT_USERAGENT,"MyGitHub/" MYGH_VERSION);
    set(CURLOPT_NOPROGRESS,0L);set(CURLOPT_XFERINFOFUNCTION,&LfsSink::cancelled);
    set(CURLOPT_XFERINFODATA,&http.progress);
    set(CURLOPT_WRITEFUNCTION,&LfsSink::write);set(CURLOPT_WRITEDATA,&sink);
    std::unique_ptr<curl_slist,decltype(&curl_slist_free_all)> list(nullptr,curl_slist_free_all);
    auto add=[&](const std::string& value){
        auto head=curl_slist_append(list.get(),value.c_str());
        require(head!=nullptr,"无法准备 LFS 请求");
        if(!list)list.reset(head);
    };
    if(method==LfsMethod::batch || method==LfsMethod::verify) {
        if(!headers.contains("Accept"))add("Accept: application/vnd.git-lfs+json");
        if(!headers.contains("Content-Type"))add("Content-Type: application/vnd.git-lfs+json");
        set(CURLOPT_POSTFIELDS,body.c_str());
    }
    if(method==LfsMethod::upload) {
        require(source!=nullptr,"缺少待上传的原件");
        if(!headers.contains("Content-Type"))add("Content-Type: application/octet-stream");
        add("Expect:");
        set(CURLOPT_UPLOAD,1L);
        set(CURLOPT_INFILESIZE_LARGE,curl_off_t(source->remaining));
        set(CURLOPT_READFUNCTION,&LfsSource::read);set(CURLOPT_READDATA,source);
    }
    if(method==LfsMethod::batch) {
        auto token=http.profile.value("token","");
        if(!token.empty()) {
            set(CURLOPT_HTTPAUTH,long(CURLAUTH_BASIC));
            set(CURLOPT_USERNAME,"x-access-token");set(CURLOPT_PASSWORD,token.c_str());
        }
    } else {
        require(headers.is_object(),"无法识别 LFS 传输请求头");
        for(auto& [key,value]:headers.items()) {
            require((key=="Authorization" || key=="Accept" || key=="Content-Type" ||
                     (method==LfsMethod::upload && (key=="Content-MD5" || key=="x-amz-acl" ||
                      key=="x-amz-content-sha256" || key=="x-amz-storage-class" || key=="x-amz-server-side-encryption"))) && value.is_string(),
                    "不支持此 LFS 传输请求头");
            auto& text=value.get_ref<const std::string&>();
            require(text.size()<=8192 && std::all_of(text.begin(),text.end(),[](unsigned char ch){
                return ch>=32 && ch<=126;
            }),"LFS 传输请求头无效");
            add(key+": "+text);
        }
    }
    if(list)set(CURLOPT_HTTPHEADER,list.get());
    require(!http.progress.cancel,"已取消 LFS 传输");
    auto rc=curl_easy_perform(c);
    long status=0;
    curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
    require(!http.progress.cancel,"已取消 LFS 传输");
    require(rc!=CURLE_PEER_FAILED_VERIFICATION,"LFS 传输证书验证失败");
    require(rc!=CURLE_WRITE_ERROR,"LFS 数据超出预期或无法写入缓存");
    require(rc==CURLE_OK,"LFS 传输失败，请检查网络和当前账号代理");
    require(status!=401 && status!=403 && status!=404,"无法访问 LFS 对象，请检查账号权限和仓库配额");
    require(status==200 || (method==LfsMethod::upload && (status==201 || status==204)),
            "LFS 服务响应异常，未跟随重定向");
}
std::string lfsActionUrl(const GitHttp& http,const Json& action) {
    auto url=action.at("href").get<std::string>();
    require(url.size()<=16384 && std::all_of(url.begin(),url.end(),[](unsigned char ch){
        return ch>32 && ch<=126 && ch!='\\' && ch!='#';
    }) && (url.starts_with("https://github-cloud.githubusercontent.com/") ||
           url.starts_with("https://objects.githubusercontent.com/") ||
           url.starts_with("https://github-cloud.s3.amazonaws.com/") ||
           url.starts_with("https://github-cloud.s3.us-east-1.amazonaws.com/") ||
           url.starts_with(http.url+"/info/lfs/objects/")),"不支持此 LFS 存储地址");
    return url;
}
void saveDownload(git_repository* repo,GitHttp& http,const Content& expected,const Json& action) {
    auto url=lfsActionUrl(http,action);
    auto target=objectPath(repo,expected.hash,true);
    File existing;
    if(verifyObject(existing,target,expected))return;
    TemporaryObject temp{target};
    temp.path+=L".download-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetCurrentThreadId());
    {
        File output;
        output.open(temp.path,GENERIC_READ|GENERIC_WRITE,CREATE_NEW);temp.owns=true;
        LfsSink sink{http.progress,expected.size,0,&output};
        lfsRequest(http,url,sink,"",LfsMethod::download,action.value("header",Json::object()));
        require(sink.received==expected.size && FlushFileBuffers(output.h),"LFS 下载长度不符或磁盘写入失败");
        require(readFile(output).hash==expected.hash,"下载的 LFS 原件 SHA-256 不符，未写入缓存");
        require(!http.progress.cancel,"已取消 LFS 下载");
    }
    objectPath(repo,expected.hash,false);
    if(MoveFileExW(temp.path.c_str(),target.c_str(),MOVEFILE_WRITE_THROUGH))temp.owns=false;
    else require(verifyObject(existing,target,expected),"无法保存下载的 LFS 对象");
}
}
Json fetchLfs(git_repository* repo,GitHttp& http,const Json& q) {
    require(q.value("confirmed",false) && q.contains("confirmedId") && q.at("confirmedId")==http.profile.value("id","") &&
            (http.profile.empty() || (!http.profile.value("id","").empty() && !http.profile.value("token","").empty())),
            "请重新核对 LFS 下载账号");
    worktree::Index index;
    check(git_repository_index(index.out(),repo));
    require(!git_index_has_conflicts(index) && git_repository_state(repo)==GIT_REPOSITORY_STATE_NONE &&
            git_repository_head_detached(repo)==0 && standardLfsOrigin(repo,index) &&
            q.at("version").at("index")==oid(git_index_checksum(index)),"请核对分支、暂存区和 LFS 配置");
    worktree::verifyHead(repo,q.at("version"));
    auto& selected=q.at("files");
    require(selected.is_array() && !selected.empty() && selected.size()<=git_index_entrycount(index),"请选择待下载的文件");
    std::map<std::string,Json> candidates;
    auto scan=checkoutCandidates(repo,index);
    for(auto& file:scan.at("files"))if(file.value("download",false)) {
        auto name=file.at("path").get<std::string>();
        candidates.emplace(name,std::move(file));
    }
    std::map<std::string,uint64_t> pending;
    for(const auto& file:selected) {
        auto name=file.at("path").get<std::string>();
        auto row=candidates.find(name);
        require(row!=candidates.end() && row->second==file,"下载项已变化，请重新选择");
        candidates.erase(row);
        auto bytes=file.at("bytes").get<uint64_t>();
        auto item=pending.emplace(file.at("sha256").get<std::string>(),bytes);
        require(item.first->second==bytes,"同一 LFS 原件的大小不一致");
    }
    http.progress.objects=unsigned(pending.size());
    while(!pending.empty()) {
        Json objects=Json::array();
        std::map<std::string,uint64_t> batch;
        while(!pending.empty() && batch.size()<100) {
            auto it=pending.begin();
            objects.push_back({{"oid",it->first},{"size",it->second}});
            batch.insert(pending.extract(it));
        }
        Json request={{"operation","download"},{"transfers",Json::array({"basic"})},
                      {"hash_algo","sha256"},{"objects",std::move(objects)}};
        LfsSink sink{http.progress,4*1024*1024};
        lfsRequest(http,http.url+"/info/lfs/objects/batch",sink,request.dump(),LfsMethod::batch);
        auto response=Json::parse(sink.response);
        auto& replies=response.at("objects");
        require(response.value("transfer","basic")=="basic" && response.value("hash_algo","sha256")=="sha256" &&
                replies.is_array() && replies.size()==batch.size(),"LFS 服务返回的对象列表不完整");
        for(auto& row:replies) {
            auto id=row.at("oid").get<std::string>();
            auto item=batch.find(id);
            require(item!=batch.end(),"LFS 返回了重复或未知的对象");
            require(!row.contains("error"),"远端缺少所选 LFS 对象或无权下载");
            require(row.at("size").is_number_unsigned() && row.at("size")==item->second,"LFS 对象大小与指针不符");
            saveDownload(repo,http,{id,item->second},row.at("actions").at("download"));
            ++http.progress.received;
            batch.erase(item);
        }
    }
    return {{"ok",true},{"downloaded",http.progress.received.load()}};
}
