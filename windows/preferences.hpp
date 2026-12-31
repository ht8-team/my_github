#pragma once
#include "vault.hpp"
#include "proxy_pool.hpp"
#include "signing_key.hpp"
#include "appearance.hpp"
#include "formatting.hpp"
#include "commit_spelling.hpp"
#include "integrations.hpp"
#include "new_repository.hpp"
#include <algorithm>
#include <array>
#include <map>

namespace prefs {
using mygh::Json;
enum Theme { light,night,systemDefault };
enum DiffPage { changesDiff,historyDiff,stashDiff,pullDiff };
using Filters=std::array<bool,4>;
inline constexpr std::array<int,10> zoomLevels{67,75,80,90,100,110,125,150,175,200};
inline constexpr std::array<int,9> widths{1,2,3,4,5,6,8,10,12};
enum class SwitchPolicy { ask,bring,leave };
struct GitSettings {
    std::string branch="main",name,email;
    bool sign=false;
    signing::Key key;
    SwitchPolicy switchPolicy=SwitchPolicy::ask;
    bool warnLongSummary=true;
    mygh::spelling::Dictionary dictionary;
    bool operator==(const GitSettings&) const=default;
    bool custom() const {return !name.empty() || !email.empty();}
    void validate() const {
        if(dictionary.size()>mygh::spelling::maxWords ||
           !std::all_of(dictionary.begin(),dictionary.end(),mygh::spelling::validKey))
            throw std::runtime_error("提交词典无效");
        mygh::gitdetail::initialBranch({{"initialBranch",branch}});
        if(key.empty()!=key.sealed.empty() || (sign && key.empty()) || key.sealed.size()>8192)
            throw std::runtime_error("提交签名设置不完整");
        if(!key.empty())mygh::sshsig::fingerprint(key.publicKey);
        if(!custom())return;
        if(name.find_first_not_of(" \t")==name.npos || name.find_first_of("\r\n<>")!=name.npos ||
           name.find('\0')!=name.npos)throw std::runtime_error("请填写有效的提交姓名");
        auto at=email.find('@');
        if(!at || at==email.npos || at+1==email.size() || email.find('@',at+1)!=email.npos ||
           email.find_first_of(" \t\r\n<>")!=email.npos || email.find('\0')!=email.npos)
            throw std::runtime_error("请填写有效的提交邮箱");
    }
};
struct Settings {
    Theme theme=systemDefault;
    int style=0;
    int tabs=4;
    int zoom=100;
    int proxyApiPort=mygh::pool::defaultApiPort;
    int textSize=13; // Workspace base in logical pixels, before DPI and zoom.
    bool split=false,absolute=false,alwaysTrees=false,autoLfs=true,reopenRepository=true,refreshOnFocus=true;
    bool underlineLinks=true,showDiffCheckMarks=true,repositoryIndicators=true,highlightCode=true,commitSpelling=true;
    mygh::formatting::Formats formats;
    Filters hideSpace{};
    std::string editor; // An empty path selects the first detected editor.
    bool commandPrompt=false;
    bool webPullSuggestion=false;
    std::map<std::string,GitSettings> git;
    bool operator==(const Settings&) const=default;
    GitSettings forAccount(const std::string& id) const {
        auto it=git.find(id);
        return it==git.end()?GitSettings{}:it->second;
    }
    const mygh::spelling::Dictionary& dictionary(const std::string& id) const {
        static const mygh::spelling::Dictionary empty;
        auto it=git.find(id);
        return it==git.end()?empty:it->second.dictionary;
    }
    bool warnLongSummary(const std::string& id) const {
        auto it=git.find(id);
        return it==git.end() || it->second.warnLongSummary;
    }
    void update(const std::string& id,const GitSettings& values) {
        values.validate();
        if(values==GitSettings{})git.erase(id);
        else git[id]=values;
    }
    Json encode() const {
        if(!editor.empty() && !integrations::localProgram(vault::fs::u8path(editor)))
            throw std::runtime_error("请选择本地编辑器的 .exe 文件");
        Json profiles=Json::object();
        for(auto& [key,value]:git) {
            value.validate();
            profiles[key]={{"branch",value.branch},{"name",value.name},{"email",value.email}};
            if(value.switchPolicy==SwitchPolicy::bring)profiles[key]["switchPolicy"]="bring";
            if(value.switchPolicy==SwitchPolicy::leave)profiles[key]["switchPolicy"]="leave";
            if(!value.warnLongSummary)profiles[key]["warnLongSummary"]=false;
            if(!value.dictionary.empty())profiles[key]["dictionary"]=value.dictionary;
            if(!value.key.empty())profiles[key]["signing"]={{"enabled",value.sign},{"public",value.key.publicKey},{"sealed",value.key.sealed}};
        }
        return {{"id","0"},{"version",1},{"theme",int(theme)},{"style",style},{"tabs",tabs},{"zoom",zoom},{"textSize",textSize},{"proxyApiPort",proxyApiPort},{"split",split},
                {"webPullSuggestion",webPullSuggestion},{"commitSpelling",commitSpelling},{"highlightCode",highlightCode},{"repositoryIndicators",repositoryIndicators},{"underlineLinks",underlineLinks},{"showDiffCheckMarks",showDiffCheckMarks},
                {"hideChanges",hideSpace[changesDiff]},{"hideHistory",hideSpace[historyDiff]},
                {"hideStash",hideSpace[stashDiff]},{"hidePull",hideSpace[pullDiff]},
                {"dateFormat",formats.date},{"timeFormat",formats.time},{"numberFormat",formats.number},
                {"refreshOnFocus",refreshOnFocus},{"reopenRepository",reopenRepository},{"absolute",absolute},{"alwaysTrees",alwaysTrees},{"autoLfs",autoLfs},{"editor",editor},{"commandPrompt",commandPrompt},{"identities",profiles}};
    }
    static Settings read(const vault::fs::path& folder) {
        std::vector<vault::fs::path> failed;
        auto records=vault::load(folder,failed);
        if(!failed.empty() || records.size()>1)throw std::runtime_error("无法读取选项");
        Settings result;
        if(records.empty())return result;
        const auto& data=records.front();
        auto mode=data.at("theme").get<int>();
        result.tabs=data.at("tabs").get<int>();
        if(data.at("id")!="0" || data.at("version")!=1 || mode<light || mode>systemDefault ||
           std::find(widths.begin(),widths.end(),result.tabs)==widths.end() || !data.at("identities").is_object())
            throw std::runtime_error("无法识别选项");
        result.theme=Theme(mode);
        if(auto zoom=data.find("zoom");zoom!=data.end() && zoom->is_number_integer())
            for(int level:zoomLevels)if(*zoom==level)result.zoom=level;
        if(auto size=data.find("textSize");size!=data.end() && size->is_number_integer())
            for(int value:{12,13,14})if(*size==value)result.textSize=value;
        if(auto it=data.find("proxyApiPort");it!=data.end() && it->is_number_integer() && *it>=1 && *it<=65535)
            result.proxyApiPort=it->get<int>();
        if(auto flag=data.find("webPullSuggestion");flag!=data.end() && flag->is_boolean())result.webPullSuggestion=flag->get<bool>();
        result.style=data.value("style",0);
        if(unsigned(result.style)>=mygh::appearance::styles.size())result.style=0;
        result.split=data.at("split").get<bool>();
        if(auto flag=data.find("commitSpelling");flag!=data.end() && flag->is_boolean())result.commitSpelling=flag->get<bool>();
        result.highlightCode=data.value("highlightCode",true);
        result.repositoryIndicators=data.value("repositoryIndicators",true);
        result.underlineLinks=data.value("underlineLinks",true);
        result.showDiffCheckMarks=data.value("showDiffCheckMarks",true);
        result.hideSpace={data.value("hideChanges",false),data.value("hideHistory",false),
                          data.value("hideStash",false),data.value("hidePull",false)};
        result.absolute=data.at("absolute").get<bool>();
        result.alwaysTrees=data.value("alwaysTrees",false);
        result.autoLfs=data.value("autoLfs",true);
        result.reopenRepository=data.value("reopenRepository",true);
        result.refreshOnFocus=data.value("refreshOnFocus",true);
        auto loadFormat=[&](const char* key,const auto& choices,std::string& dest) {
            auto it=data.find(key);
            if(it==data.end() || !it->is_string())return;
            const auto& value=it->get_ref<const std::string&>();
            if(std::find(choices.begin(),choices.end(),std::string_view(value))!=choices.end())dest=value;
        };
        loadFormat("dateFormat",mygh::formatting::dates,result.formats.date);
        loadFormat("timeFormat",mygh::formatting::times,result.formats.time);
        loadFormat("numberFormat",mygh::formatting::numbers,result.formats.number);
        result.editor=data.value("editor","");
        result.commandPrompt=data.value("commandPrompt",false);
        if(!result.editor.empty() && !integrations::localProgram(vault::fs::u8path(result.editor)))
            throw std::runtime_error("无法读取外部编辑器路径");
        for(auto& [key,entry]:data.at("identities").items()) {
            GitSettings profile{entry.at("branch").get<std::string>(),entry.at("name").get<std::string>(),entry.at("email").get<std::string>()};
            if(auto policy=entry.find("switchPolicy");policy!=entry.end()) {
                if(*policy=="bring")profile.switchPolicy=SwitchPolicy::bring;
                if(*policy=="leave")profile.switchPolicy=SwitchPolicy::leave;
            }
            if(auto warn=entry.find("warnLongSummary");warn!=entry.end() && warn->is_boolean())
                profile.warnLongSummary=warn->get<bool>();
            if(auto words=entry.find("dictionary");words!=entry.end() && words->is_array()) {
                for(const auto& word:*words) {
                    if(profile.dictionary.size()>=mygh::spelling::maxWords)break;
                    if(word.is_string() && mygh::spelling::validKey(word.get_ref<const std::string&>()))
                        profile.dictionary.insert(word.get_ref<const std::string&>());
                }
            }
            if(entry.contains("signing")) {
                auto& record=entry.at("signing");
                profile.sign=record.at("enabled").get<bool>();
                profile.key={record.at("public").get<std::string>(),record.at("sealed").get<std::string>()};
            }
            result.update(key,profile);
        }
        return result;
    }
    // Keep credentials in their existing vault. One atomic preferences record
    // prevents a failed save from applying just the appearance or just Git.
    void save(const vault::fs::path& folder,const Settings& expected) const {
        vault::fs::create_directories(folder);
        auto lock=CreateFileW((folder/L"settings.lock").c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,
            FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
        if(lock==INVALID_HANDLE_VALUE)throw std::runtime_error("选项正被其他窗口使用");
        struct Close {HANDLE file;~Close(){CloseHandle(file);}} close{lock};
        if(read(folder)!=expected)throw std::runtime_error("选项已变化，请重新打开应用");
        vault::save(encode(),folder);
    }
};
}
