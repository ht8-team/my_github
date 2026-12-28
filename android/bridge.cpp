#include <algorithm>
#include "github.hpp"
#include <jni.h>

namespace {
std::string bytes(JNIEnv* env, jbyteArray src) {
    std::string data(env->GetArrayLength(src), '\0');
    env->GetByteArrayRegion(src, 0, static_cast<jsize>(data.size()), reinterpret_cast<jbyte*>(data.data()));
    return data;
}
}
// UTF-8 byte arrays avoid modified UTF-8 corruption for supplementary characters.
extern "C" JNIEXPORT jbyteArray JNICALL
Java_team_ht8_mygithub_MainActivity_call(JNIEnv* env, jclass, jbyteArray profile,
                                         jbyteArray request, jbyteArray ca) {
    std::string out;
    try {
        out = mygh::execute(mygh::Json::parse(bytes(env, profile)),
                            mygh::Json::parse(bytes(env, request)), bytes(env, ca)).dump();
    } catch (...) {
        out = R"({"ok":false,"error":"无效的请求数据"})";
    }
    auto result = env->NewByteArray(static_cast<jsize>(out.size()));
    if (result) env->SetByteArrayRegion(result, 0, static_cast<jsize>(out.size()),
                                        reinterpret_cast<const jbyte*>(out.data()));
    return result;
}

#include "backup.hpp"
extern "C" JNIEXPORT jbyteArray JNICALL
Java_team_ht8_mygithub_MainActivity_backup(JNIEnv* env,jclass,jbyteArray data,jbyteArray password) {
    struct Secret {
        std::string value;
        ~Secret() {
            volatile char* p=value.data();
            for (size_t i=0;i<value.size();++i) p[i]=0;
        }
    };
    try {
        Secret input{bytes(env,data)}, pass{bytes(env,password)};
        auto out=mygh::makeBackup(mygh::Json::parse(input.value),pass.value);
        auto array=env->NewByteArray(static_cast<jsize>(out.size()));
        if (array) env->SetByteArrayRegion(array,0,static_cast<jsize>(out.size()),
                                            reinterpret_cast<const jbyte*>(out.data()));
        return array;
    } catch (...) { return nullptr; }
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_team_ht8_mygithub_MainActivity_restore(JNIEnv* env,jclass,jbyteArray data,jbyteArray password) {
    struct Secret {
        std::string value;
        ~Secret() {
            volatile char* p=value.data();
            for(size_t i=0;i<value.size();++i)p[i]=0;
        }
    };
    try {
        Secret pw{bytes(env,password)};
        Secret out{mygh::readBackup(bytes(env,data),pw.value).dump()};
        auto array=env->NewByteArray(static_cast<jsize>(out.value.size()));
        if(array)env->SetByteArrayRegion(array,0,static_cast<jsize>(out.value.size()),
            reinterpret_cast<const jbyte*>(out.value.data()));
        return array;
    } catch(...) {return nullptr;}
}

#include <unistd.h>
extern "C" JNIEXPORT jbyteArray JNICALL
Java_team_ht8_mygithub_MainActivity_download(JNIEnv* env,jclass,jbyteArray profile,jbyteArray asset,jbyteArray ca,jint fd) {
    std::string out=R"({"ok":false,"error":"无法保存附件"})";
    int copy=dup(fd);
    if(copy>=0) {
        if(FILE* file=fdopen(copy,"wb")) {
            try {
                out=mygh::download(mygh::Json::parse(bytes(env,profile)),
                    mygh::Json::parse(bytes(env,asset)),file,bytes(env,ca)).dump();
            } catch(...) {}
            if(fclose(file)!=0)out=R"({"ok":false,"error":"无法写入文件"})";
        } else close(copy);
    }
    auto result=env->NewByteArray(static_cast<jsize>(out.size()));
    if(result)env->SetByteArrayRegion(result,0,static_cast<jsize>(out.size()),
        reinterpret_cast<const jbyte*>(out.data()));
    return result;
}

#include "webdav.hpp"
extern "C" JNIEXPORT jbyteArray JNICALL
Java_team_ht8_mygithub_MainActivity_dav(JNIEnv* env,jclass,jbyteArray config,jbyteArray pass,jbyteArray profiles,jbyteArray ca) {
    using mygh::Json;
    std::string out;
    try {
        auto result=mygh::syncProfiles(Json::parse(bytes(env,config)),bytes(env,pass),
            profiles?Json::parse(bytes(env,profiles)):Json(nullptr),bytes(env,ca));
        out=Json{{"result",std::move(result)}}.dump();
    } catch(const Json::exception&) {
        out=R"({"error":"无效的备份档案"})";
    } catch(const std::runtime_error& e) {
        out=Json{{"error",e.what()}}.dump();
    } catch(...) {return nullptr;}
    auto array=env->NewByteArray(static_cast<jsize>(out.size()));
    if(array)env->SetByteArrayRegion(array,0,static_cast<jsize>(out.size()),reinterpret_cast<const jbyte*>(out.data()));
    std::fill(out.begin(),out.end(),'\0');
    return array;
}
