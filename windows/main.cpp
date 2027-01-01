#include "membership.hpp"
#include "preferences.hpp"
#include "ui.h"
#include "backup.hpp"
#include "proxy_pool.hpp"
#include "webdav.hpp"
#include "login.hpp"
#include <commdlg.h>
#include <richedit.h>
#include <io.h>
#include <fcntl.h>
#include <share.h>
#include <sys/stat.h>
#include <commctrl.h>
#include <shellapi.h>
#include <future>
#include <optional>
#include <memory>
#include <mutex>
#include <utility>
#include <tuple>
#include <map>
#include <set>
#include <dwmapi.h>
#include <algorithm>
#include <chrono>
#include <compare>
#include <cwctype>
#include <cwchar>
#include <ctime>
#include <string_view>
#include <span>
#include "local.hpp"
#include "completion.hpp"
#include "edit_history.hpp"
#include "inline_diff.hpp"
#include "patch_text.hpp"
#include "diff_syntax.hpp"
#include "ignore.hpp"
#include "new_repository.hpp"
#include "remote.hpp"
#include <objidl.h>
#include <wincodec.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include "spelling.hpp"
using std::min;
using std::max;
#include <gdiplus.h>
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {
using mygh::Json;
using namespace std::chrono_literals;
HINSTANCE app;
#include "workspace_zoom.inc"
HBRUSH rail, paper;
bool dark=false,localMode=false,localLog=false;
COLORREF canvas,surface,ink,accent,highlight,muted,toolbar,blue,actionHover,actionDown;
int appliedStyle=0;
constexpr COLORREF fromRgb(unsigned value) {return RGB(value>>16,value>>8,value);}
void applyPalette(int style=0) {
    appliedStyle=style;
    auto colors=mygh::appearance::colors(style,dark);
    toolbar=fromRgb(colors.bar);blue=fromRgb(colors.action);
    actionHover=fromRgb(mygh::appearance::blend(colors.action,0,15));
    actionDown=fromRgb(mygh::appearance::blend(colors.action,0,30));
    canvas=fromRgb(colors.canvas);surface=fromRgb(colors.paper);
    ink=dark?RGB(237,243,250):RGB(23,39,59);
    accent=fromRgb(colors.link);highlight=fromRgb(colors.selection);
    muted=dark?RGB(163,181,204):RGB(82,105,129);
    if(rail)DeleteObject(rail);
    if(paper)DeleteObject(paper);
    rail=CreateSolidBrush(canvas);paper=CreateSolidBrush(surface);
}
struct Draft {std::wstring title,body,path;};
struct Workspace {
    int tab=NAV;
    std::map<int,std::vector<Json>> screens;
    std::map<std::string,Draft> drafts;
};
std::map<std::string,Workspace> workspaces;
int nav = NAV;
const char* ops[] = {"repos","stars","issues","pulls","inbox"};
const wchar_t* titles[] = {L"我的仓库",L"我的收藏",L"Issues",L"Pull Requests",L"未读消息"};
std::vector<Json> accounts, history;
Json rows = Json::array();
int selected = -1;
prefs::Settings preferences;
bool optionsUnavailable=false;
#ifdef MYGH_SCREEN_FIXTURE
std::filesystem::path fixtureSettings;
bool fixtureSystemDark=false;
std::string fixtureBrowserUrl;
#endif
std::filesystem::path settingsFolder() {
#ifdef MYGH_SCREEN_FIXTURE
    return fixtureSettings;
#else
    return vault::root().parent_path()/L"preferences";
#endif
}
bool themeIsDark(prefs::Theme theme) {
    if(theme!=prefs::systemDefault)return theme==prefs::night;
#ifdef MYGH_SCREEN_FIXTURE
    return fixtureSystemDark;
#else
    DWORD light=1,size=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    return light==0;
#endif
}
std::string settingsOwner(){return selected<0?"0":accounts.at(selected).at("id").get<std::string>();}
prefs::GitSettings gitSettings(){return preferences.forAccount(settingsOwner());}
unsigned generation = 0;
struct Pending {
    unsigned version;
    std::future<Json> future;
    bool preview=false;
};
bool waitingForReadme=false;
std::vector<Pending> jobs;

std::wstring wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),nullptr,0);
    std::wstring w(n,0);
    MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),w.data(),n);
    return w;
}
std::wstring text(HWND h,int id) {
    HWND item=GetDlgItem(h,id);
    std::wstring w(GetWindowTextLengthW(item)+1,0);
    w.resize(GetWindowTextW(item,w.data(),static_cast<int>(w.size())));
    return w;
}
std::string toUtf8(const std::wstring& w) {
    int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,nullptr,0,nullptr,nullptr);
    std::string s(n,0);
    WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,s.data(),n,nullptr,nullptr);
    if(!s.empty())s.pop_back();
    return s;
}
std::string readField(HWND h,int id) {
    auto w=text(h,id);
    auto result=toUtf8(w);
    SecureZeroMemory(w.data(),w.size()*sizeof(wchar_t));
    return result;
}
void set(HWND h,int id,const std::wstring& s){SetDlgItemTextW(h,id,s.c_str());}
void enabled(HWND h,int id,bool on){ EnableWindow(GetDlgItem(h,id),on); }
LRESULT send(HWND h,int id,UINT msg,WPARAM w=0,LPARAM l=0){return SendDlgItemMessageW(h,id,msg,w,l);}
#include "image_decode.inc"
#include "scrollbars.inc"
#include "dialogs.inc"
const wchar_t* chineseUiFace();
#include "reader.inc"
#include "workbench.inc"
void arrange(HWND h);
void syncToolbar(HWND h);
void show(HWND h,const Json& r);
std::future<Json> request(Json p,Json q) {
    return std::async(std::launch::async,[p=std::move(p),q=std::move(q)]{return mygh::execute(p,q);});
}
bool browser(HWND h,const std::string& url) {
#ifdef MYGH_SCREEN_FIXTURE
    fixtureBrowserUrl=url;return true;
#else
    if((INT_PTR)ShellExecuteW(h,L"open",wide(url).c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32)return true;
    set(h,INFO,L"无法打开默认浏览器");return false;
#endif
}
std::string display(const Json& p) { return (p.contains("sshRepo")?"":"@")+p.value("login",""); }

#include "backup_key.inc"
INT_PTR CALLBACK zipProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        styleDialog(h);SetWindowLongPtrW(h,DWLP_USER,l);
        reinterpret_cast<BackupKey*>(l)->init(h,PASS_INPUT);
        return TRUE;
    }
    if(msg!=WM_COMMAND) return FALSE;
    auto key=reinterpret_cast<BackupKey*>(GetWindowLongPtrW(h,DWLP_USER));
    if(!key)return FALSE;
    if(LOWORD(w)==FORGET_BACKUP){key->forget(h,PASS_INPUT);return TRUE;}
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK) return FALSE;
    struct Secret {
        std::string value;
        ~Secret(){SecureZeroMemory(value.data(),value.size());}
    };
    try {
        Secret pw;
        if(!key->take(h,PASS_INPUT,pw.value))return TRUE;
        auto bytes=mygh::makeBackup(accounts,pw.value);
        mygh::readBackup(std::string(bytes.begin(),bytes.end()),pw.value);
        wchar_t file[MAX_PATH]=L"MyGitHub-backup.zip";
        OPENFILENAMEW dialog{sizeof dialog};
        dialog.hwndOwner=h;dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;
        dialog.lpstrDefExt=L"zip";dialog.lpstrFilter=L"ZIP (*.zip)\0*.zip\0";
        dialog.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_NOREADONLYRETURN;
        dialog.lpstrTitle=L"另存为新的加密 ZIP 文件";
        if(!GetSaveFileNameW(&dialog))return TRUE;
        HANDLE out=CreateFileW(file,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(out==INVALID_HANDLE_VALUE){set(h,INFO,L"请使用未占用的新文件名，并检查目录权限");return TRUE;}
        DWORD count=0;
        bool ok=WriteFile(out,bytes.data(),static_cast<DWORD>(bytes.size()),&count,nullptr)
                && count==bytes.size() && FlushFileBuffers(out);
        if(!CloseHandle(out) || !ok){DeleteFileW(file);set(h,INFO,L"写入失败，请重试");return TRUE;}
        key->remember(h,pw.value);set(h,PASS_INPUT,L"");
        EndDialog(h,IDOK);
    } catch(...) {set(h,INFO,L"无法加密备份，请重试");}
    return TRUE;
}

std::string loginClient(const Json& profile) {
    auto client=mygh::defaultClient();
    if(client.empty())client=profile.value("client","");
    if(client.empty())for(const auto& account:accounts) {
        client=account.value("client","");
        if(!client.empty())break;
    }
    return client;
}
void updateMode(HWND h,const Json& p) {
    bool ssh=IsDlgButtonChecked(h,SSH_MODE)==BST_CHECKED;
    bool web=IsDlgButtonChecked(h,AUTH_WEB)==BST_CHECKED;
    auto show=[&](int id,bool on){ShowWindow(GetDlgItem(h,id),on?SW_SHOWNA:SW_HIDE);};
    for(int id:{SSH_HINT,SSH_REPO,SSH_KEY,SSH_CERT,SSH_CLEAR,SSH_PHRASE})show(id,ssh);
    for(int id:{WEB_HINT,WEB_SCOPE,NOTICE_SCOPE})show(id,web);
    bool setup=web && mygh::exchangeOrigin().empty() && loginClient(p).empty();
    show(DEVICE_LOGIN,web && !setup);
    show(WEB_SETUP_HINT,setup);
    if(web)set(h,WEB_HINT,setup?L"首次使用需设置 OAuth Client ID。设置后，在 GitHub 官网输入密码或使用通行密钥。":
        L"在 GitHub.com 使用账号密码或通行密钥登录，按官网提示完成验证。");
    for(int id:{TOKEN_INPUT,TOKEN_HINT,AUTH_VERIFY})show(id,!web && !ssh);
    set(h,IDOK,setup?L"设置 GitHub 登录…":web?L"继续登录 GitHub.com":p.contains("id")?L"保存设置":L"验证并保存");
    set(h,SSH_KEY,p.value("sshKey","").empty()?L"选择私钥":L"更换私钥");
    set(h,SSH_CERT,p.value("sshCert","").empty()?L"选择证书（可选）":L"更换证书");
    set(h,INFO,web?L"授权保存在当前 Windows 用户下。网页登录使用系统浏览器自己的网络。":
        ssh?L"保存前会读取分支。更换仓库或密钥请新建档案。":L"令牌由 Windows 加密保存。请勿在此填写 GitHub 网页密码。");
    SendMessageW(h,DM_SETDEFID,IDOK,0);
}
void pickSsh(HWND h,Json& p,bool cert) {
    wchar_t file[MAX_PATH]{};
    OPENFILENAMEW dialog{sizeof dialog};
    dialog.hwndOwner=h;dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;
    dialog.lpstrFilter=L"All files\0*.*\0";
    dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    dialog.lpstrTitle=cert?L"选择 OpenSSH 用户证书 (*-cert.pub)":L"选择 SSH 私钥";
    if(!GetOpenFileNameW(&dialog))return;
    try {
        std::ifstream stream(std::filesystem::path(file),std::ios::binary);
        std::string bytes(65537,'\0');
        stream.read(bytes.data(),bytes.size());
        bytes.resize(static_cast<size_t>(stream.gcount()));
        if(stream.bad() || bytes.empty() || bytes.size()>65536 || bytes.find('\0')!=std::string::npos)
            throw std::runtime_error("file");
        p[cert?"sshCert":"sshKey"]=std::move(bytes);
        updateMode(h,p);
    } catch (...) {set(h,INFO,L"请选择 64 KiB 以内的私钥或证书文件");}
}

std::wstring routeName(const Json& profile);
struct DeviceFlow {
    Json route=Json::object();
    std::string client, device, token, session, url, service;
    bool web=false,full=false,notices=false,automatic=false;
    ~DeviceFlow() { if(!session.empty())mygh::cancelBrowserLogin(session); }
    std::future<Json> task;
    ULONGLONG end=0,next=0;
    int delay=5;
    ULONGLONG secondsShown=0;
    void countdown(HWND h,ULONGLONG now) {
        auto seconds=end>now?(end-now+999)/1000:0;
        if(seconds==secondsShown)return;
        secondsShown=seconds;
        set(h,DEVICE_TIME,seconds?L"等待 GitHub 授权    ·    "+std::to_wstring(seconds/60)+L":"+
            (seconds%60<10?L"0":L"")+std::to_wstring(seconds%60)+L" 后过期":L"设备码已过期");
    }
    void devicePage(HWND h,bool verify) {
        bool settings=!verify && !automatic;
        for(int id:{OAUTH_FIELD,DEVICE_CLIENT,FULL_SCOPE,NOTICE_SCOPE,REGISTER_APP})
            ShowWindow(GetDlgItem(h,id),settings?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,VERIFY_CODE),verify?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,COPY_DEVICE),verify?SW_SHOWNA:SW_HIDE);
        ShowWindow(GetDlgItem(h,DEVICE_TIME),settings?SW_HIDE:SW_SHOWNA);
        ShowWindow(GetDlgItem(h,LOGIN_LINK),verify?SW_SHOWNA:SW_HIDE);
        set(h,DEVICE_CAPTION,verify?L"在浏览器中登录":settings?L"设置 GitHub 登录":L"获取设备码");
        set(h,DEVICE_STEP,verify?L"第 2 步，共 2 步":L"第 1 步，共 2 步");
        set(h,DEVICE_GUIDE,verify?L"打开 github.com/login/device，输入下方设备码。请核对登录账号、应用名称和权限，再决定是否授权。":
            settings?L"填写已启用 Device Flow 的 OAuth App 的公开 Client ID。账号密码和二次验证都在 GitHub 官网完成。":
            L"获取设备码后，可在已登录目标账号的浏览器中打开 GitHub。密码和二次验证只在官网填写。");
        if(automatic && !verify)set(h,DEVICE_TIME,full?L"申请权限 · 个人资料、仓库读写和通知":
            notices?L"申请权限 · 个人资料和通知":L"申请权限 · 只读个人资料");
        RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    }
};
bool validClientField(HWND h) {
    try {mygh::checkClient(readField(h,OAUTH_FIELD));return true;}
    catch(const std::runtime_error&) {return false;}
}
INT_PTR CALLBACK deviceProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto state=reinterpret_cast<DeviceFlow*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG){
        styleDialog(h);
        SetWindowLongPtrW(h,DWLP_USER,l);
        auto& flow=*reinterpret_cast<DeviceFlow*>(l);
        if(flow.web) {
            send(h,DEVICE_CAPTION,WM_SETFONT,(WPARAM)heading,TRUE);
            send(h,DEVICE_GUIDE,WM_SETFONT,(WPARAM)smallFont,TRUE);
            set(h,DEVICE_GUIDE,wide("授权服务  "+flow.service));
            set(h,INFO,L"链接仅供本机本次登录，10 分钟内有效。请勿转发。");
            if(!SetTimer(h,5,450,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
            SetFocus(GetDlgItem(h,IDOK));return FALSE;
        }
        CheckDlgButton(h,FULL_SCOPE,flow.full?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,NOTICE_SCOPE,flow.notices && !flow.full?BST_CHECKED:BST_UNCHECKED);
        enabled(h,NOTICE_SCOPE,!flow.full);
        send(h,DEVICE_CAPTION,WM_SETFONT,(WPARAM)heading,TRUE);
        for(int id:{DEVICE_STEP,DEVICE_TIME,INFO})send(h,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
        send(h,VERIFY_CODE,WM_SETFONT,(WPARAM)brandFont,TRUE);
        send(h,OAUTH_FIELD,EM_SETCUEBANNER,TRUE,(LPARAM)L"OAuth Client ID");
        set(h,OAUTH_FIELD,wide(flow.client));
        bool ready=validClientField(h);
        flow.automatic=flow.automatic && ready;
        flow.devicePage(h,false);
        enabled(h,IDOK,ready);
        if(flow.automatic && ready)PostMessageW(h,WM_COMMAND,IDOK,0);
        if(flow.client.empty())set(h,INFO,L"没有 Client ID？可注册 OAuth App，或返回选择 Token 登录。请勿填写 Client Secret。");
        return TRUE;
    }
    if(!state)return FALSE;
    auto& f=*state;
    if(msg==WM_DRAWITEM && w==DEVICE_DIVIDER) {
        auto item=reinterpret_cast<DRAWITEMSTRUCT*>(l);
        FillRect(item->hDC,&item->rcItem,paper);
        RECT line=item->rcItem;line.bottom=line.top+1;
        SetDCBrushColor(item->hDC,dark?RGB(52,61,72):RGB(213,220,228));
        FillRect(item->hDC,&line,(HBRUSH)GetStockObject(DC_BRUSH));return TRUE;
    }
    if(!f.web && msg==WM_COMMAND && LOWORD(w)==OAUTH_FIELD && HIWORD(w)==EN_CHANGE && !f.task.valid() && f.device.empty()) {
        bool ready=validClientField(h);
        enabled(h,IDOK,ready);
        set(h,INFO,ready?L"请在 GitHub 官网核对应用名称和所申请的权限，再决定是否授权。":
            L"请填写启用了 Device Flow 的有效公开 Client ID。请勿填写 Client Secret。");
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==FULL_SCOPE) {
        bool full=IsDlgButtonChecked(h,FULL_SCOPE)==BST_CHECKED;
        if(full)CheckDlgButton(h,NOTICE_SCOPE,BST_UNCHECKED);
        enabled(h,NOTICE_SCOPE,!full);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==REGISTER_APP) {
        browser(h,"https://github.com/settings/applications/new");return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==COPY_DEVICE) {
        if(f.web || f.device.empty() || GetTickCount64()>=f.end)return TRUE;
        Reader code;code.original=readField(h,VERIFY_CODE);
        if(!code.original.empty())code.copy(h,L"已复制设备码。仅在 github.com/login/device 粘贴，请勿转发。",INFO,true);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==LOGIN_LINK) {
        if(f.web?f.url.empty():(f.device.empty() || GetTickCount64()>=f.end))return TRUE;
        Reader link;link.original=f.web?f.url:"https://github.com/login/device";
        link.copy(h,f.web?L"已复制，请粘贴到本机目标浏览器。不要将链接发给他人。":
            L"已复制 GitHub 网址，请在目标浏览器打开并输入上方设备码。",INFO,true);
        return TRUE;
    }
    if(f.web && msg==WM_COMMAND && LOWORD(w)==IDOK) {
        if(!f.url.empty())browser(h,f.url);
        return TRUE;
    }
    if(f.web && msg==WM_TIMER) {
        if(!f.task.valid()) {
            f.task=request(f.route,{{"op","browserPoll"},{"session",f.session}});
        } else if(f.task.wait_for(0s)==std::future_status::ready) {
            auto reply=f.task.get();
            if(reply.value("pending",false))return TRUE;
            KillTimer(h,5);
            SetForegroundWindow(h);
            if(reply.value("ok",false)) {
                f.token=reply.at("token").get<std::string>();EndDialog(h,IDOK);
            } else {
                set(h,INFO,wide(reply.value("error","")+"。请重试或使用设备码登录。"));
                f.url.clear();enabled(h,LOGIN_LINK,false);enabled(h,IDOK,false);
            }
        }
        return TRUE;
    }
    auto fail=[&](const std::wstring& message) {
        KillTimer(h,5);f.device.clear();f.secondsShown=0;set(h,VERIFY_CODE,L"");f.devicePage(h,false);set(h,INFO,message);
        set(h,IDOK,L"重新获取");enabled(h,IDOK,true);enabled(h,OAUTH_FIELD,true);enabled(h,FULL_SCOPE,true);enabled(h,NOTICE_SCOPE,IsDlgButtonChecked(h,FULL_SCOPE)!=BST_CHECKED);
    };
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){
        if(f.task.valid())jobs.push_back({0,std::move(f.task)});
        EndDialog(h,IDCANCEL);return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK){
        if(!f.device.empty()){
            if(GetTickCount64()>=f.end){if(!f.task.valid())fail(L"设备码已过期");return TRUE;}
            browser(h,"https://github.com/login/device");return TRUE;
        }
        if(f.task.valid() || !validClientField(h))return TRUE;
        f.client=readField(h,OAUTH_FIELD);
        enabled(h,IDOK,false);enabled(h,OAUTH_FIELD,false);enabled(h,FULL_SCOPE,false);enabled(h,NOTICE_SCOPE,false);
        set(h,INFO,L"正在请求设备码…");
        f.task=request(f.route,{{"op","deviceStart"},{"client",f.client},{"privateRepos",IsDlgButtonChecked(h,FULL_SCOPE)==BST_CHECKED},{"notifications",IsDlgButtonChecked(h,NOTICE_SCOPE)==BST_CHECKED}});
        SetTimer(h,5,150,nullptr);return TRUE;
    }
    if(msg!=WM_TIMER)return FALSE;
    auto now=GetTickCount64();
    if(!f.device.empty())f.countdown(h,now);
    if(f.task.valid()) {
        if(f.task.wait_for(0s)!=std::future_status::ready)return TRUE;
        auto r=f.task.get();
        if(!r.value("ok",false)){fail(wide(r.value("error","")));return TRUE;}
        if(r.contains("token")){
            f.token=r.value("token","");EndDialog(h,IDOK);return TRUE;
        }
        if(r.contains("device")){
            f.device=r.value("device","");
            f.end=now+r.value("expires",900)*1000ULL;
            set(h,VERIFY_CODE,wide(r.value("code","")));
            f.devicePage(h,true);f.countdown(h,now);
            set(h,INFO,L"客户端连接："+routeName(f.route)+L"。浏览器使用自己的代理，请核对账号，勿转发设备码。");
            set(h,IDOK,L"打开 GitHub");enabled(h,IDOK,true);SetFocus(GetDlgItem(h,IDOK));
        }
        f.delay=r.value("interval",5);f.next=now+f.delay*1000ULL;
    } else if(now>=f.end) fail(L"设备码已过期");
    else if(now>=f.next) {
        f.task=request(f.route,{{"op","devicePoll"},{"client",f.client},{"device",f.device},{"interval",f.delay}});
    }
    return TRUE;
}
struct Editor {
    Json data;
    std::future<Json> task;
    bool save=false,quick=false,forPublish=false,forClone=false;
    bool full=false,notices=false,setup=false,restoring=false;
    int index=-1;
    bool assigning=false;
    Json assigned;
};
#include "directory.inc"
#include "authorize.inc"
#include "signin.inc"

void enableFields(HWND h, bool ready) {
    if(GetDlgItem(h,ACCOUNT_MORE)) {
        for(int id:{IDOK,ACCOUNT_MORE,LOGIN_TOKEN,OAUTH_FIELD,REGISTER_APP,WEB_SCOPE})enabled(h,id,ready);
        enabled(h,NOTICE_SCOPE,ready && IsDlgButtonChecked(h,WEB_SCOPE)!=BST_CHECKED);
        return;
    }
    bool proxy=accountRoute(h)>0;
    ShowWindow(GetDlgItem(h,NETWORK_HINT),proxy?SW_HIDE:SW_SHOWNA);
    for(int id:{SERVER,PORT_INPUT,USER_INPUT,PASS_INPUT,PROXY_SERVER_LABEL,PROXY_USER_LABEL,PROXY_PASS_LABEL}) {
        ShowWindow(GetDlgItem(h,id),proxy?SW_SHOWNA:SW_HIDE);
        enabled(h,id,ready && proxy);
    }
    for (int id:{IDOK,PROFILE_NOTE,PROFILE_GROUP,ROUTE_PICK,POOL_PORT,ASSIGN_PROXY,TEST_BUTTON,AUTH_VERIFY,DEVICE_LOGIN,
            WEB_SCOPE,TOKEN_INPUT,NET_DIRECT,NET_HTTP,NET_SOCKS,DELETE_ACCOUNT,SSH_REPO,SSH_KEY,SSH_CERT,SSH_CLEAR,SSH_PHRASE})
        enabled(h,id,ready);
    auto editor=reinterpret_cast<Editor*>(GetWindowLongPtrW(h,DWLP_USER));
    bool savedSsh=editor->index>=0 && editor->data.contains("sshRepo");
    enabled(h,AUTH_WEB,ready && !savedSsh);enabled(h,AUTH_TOKEN,ready && !savedSsh);
    enabled(h,SSH_MODE,ready && !editor->forClone && !editor->forPublish && (editor->index<0 || savedSsh));
    enabled(h,NOTICE_SCOPE,ready && IsDlgButtonChecked(h,WEB_SCOPE)!=BST_CHECKED);
}
INT_PTR CALLBACK editProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto e=reinterpret_cast<Editor*>(GetWindowLongPtrW(h,DWLP_USER));
    if (msg==WM_INITDIALOG) {
        e=reinterpret_cast<Editor*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        if(GetDlgItem(h,ACCOUNT_MORE)){initSignIn(h,*e);return FALSE;}
        for(int id:{LOGIN_TITLE,ROUTE_TITLE})send(h,id,WM_SETFONT,(WPARAM)heading,TRUE);
        const auto& p=e->data;
        int method=p.contains("sshRepo")?SSH_MODE:e->quick?AUTH_WEB:AUTH_TOKEN;
        CheckDlgButton(h,method,BST_CHECKED);
        CheckDlgButton(h,WEB_SCOPE,e->full?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,NOTICE_SCOPE,e->notices?BST_CHECKED:BST_UNCHECKED);
        send(h,TOKEN_INPUT,EM_SETCUEBANNER,TRUE,(LPARAM)L"GitHub personal access token");
        send(h,PROFILE_GROUP,EM_SETCUEBANNER,TRUE,(LPARAM)L"例如，工作");
        send(h,PROFILE_NOTE,EM_SETCUEBANNER,TRUE,(LPARAM)L"可选");
        send(h,SSH_REPO,EM_SETCUEBANNER,TRUE,(LPARAM)L"仓库 owner/repo");
        send(h,SSH_PHRASE,EM_SETCUEBANNER,TRUE,(LPARAM)L"私钥口令（可选）");
        set(h,SSH_REPO,wide(p.value("sshRepo","")));
        set(h,SSH_PHRASE,wide(p.value("sshPass","")));
        set(h,TOKEN_INPUT,wide(p.value("token","")));
        updateMode(h,p);
        if(e->restoring) {
            set(h,IDOK,L"验证并登录");
            set(h,INFO,L"正在恢复 "+wide(display(p))+L"。请核对代理，授权仍有效时可直接验证并登录。");
        }
        if(e->forClone)set(h,INFO,L"克隆私有仓库时，请授予仓库读取权限。");
        if(e->forPublish)set(h,INFO,L"发布仓库需勾选「仓库读写和通知」，或使用具备建仓和推送权限的 Token。");
        set(h,PROFILE_NOTE,wide(p.value("note","")));
        set(h,PROFILE_GROUP,wide(p.value("group","")));
        send(h,POOL_PORT,EM_SETLIMITTEXT,5);
        SetDlgItemInt(h,POOL_PORT,preferences.proxyApiPort,FALSE);
        fillRoute(h,p,true);
        ShowWindow(GetDlgItem(h,DELETE_ACCOUNT),e->index<0 || e->restoring?SW_HIDE:SW_SHOW);
        enableFields(h,true);
        SetFocus(GetDlgItem(h,method));
        if(e->index>=0) SetWindowTextW(h,(L"账号设置  ·  "+wide(display(p))).c_str());
        return FALSE;
    }
    if(!e) return FALSE;
    if(msg==WM_DRAWITEM && w==ACCOUNT_RULE) {
        auto draw=reinterpret_cast<DRAWITEMSTRUCT*>(l);
        SetDCBrushColor(draw->hDC,dark?RGB(52,61,72):RGB(213,220,228));
        FillRect(draw->hDC,&draw->rcItem,(HBRUSH)GetStockObject(DC_BRUSH));
        return TRUE;
    }
    if (msg==WM_COMMAND) {
        int action=LOWORD(w);
        bool compact=GetDlgItem(h,ACCOUNT_MORE)!=nullptr;
        if(compact) {
            bool setup=e->setup;
            if(action==OAUTH_FIELD && HIWORD(w)==EN_CHANGE && !e->task.valid()) {
                enabled(h,IDOK,validClientField(h));return TRUE;
            }
            if(action==REGISTER_APP){browser(h,"https://github.com/settings/applications/new");return TRUE;}
            if((action==ACCOUNT_MORE || action==LOGIN_TOKEN) && !e->task.valid()) {
                if(action==LOGIN_TOKEN)e->quick=false;
                e->full=IsDlgButtonChecked(h,WEB_SCOPE)==BST_CHECKED;
                e->notices=IsDlgButtonChecked(h,NOTICE_SCOPE)==BST_CHECKED;
                e->data=Json::object();
                if(action==ACCOUNT_MORE && setup && validClientField(h))e->data["client"]=readField(h,OAUTH_FIELD);
                EndDialog(h,ACCOUNT_MORE);return TRUE;
            }
            if(action==IDOK && setup && !validClientField(h))return TRUE;
        }
        if(action==IDOK && (compact || IsDlgButtonChecked(h,AUTH_WEB)==BST_CHECKED))action=OAUTH_LOGIN;
        switch(action) {
        case ASSIGN_PROXY:
            if(!compact && !e->task.valid())beginAssignment(h,*e);
            return TRUE;
        case ROUTE_PICK: openRoutes(h,true);enableFields(h,true);return TRUE;
        case WEB_SCOPE: {
            bool full=IsDlgButtonChecked(h,WEB_SCOPE)==BST_CHECKED;
            if(full)CheckDlgButton(h,NOTICE_SCOPE,BST_UNCHECKED);
            enabled(h,NOTICE_SCOPE,!full);return TRUE;
        }
        case AUTH_WEB: case AUTH_TOKEN: case SSH_MODE:
            if(HIWORD(w)==BN_CLICKED)updateMode(h,e->data);
            return TRUE;
        case SSH_KEY: case SSH_CERT: pickSsh(h,e->data,LOWORD(w)==SSH_CERT);return TRUE;
        case SSH_CLEAR: e->data.erase("sshCert");updateMode(h,e->data);return TRUE;
        case NET_DIRECT: case NET_HTTP: case NET_SOCKS:
            if(HIWORD(w)==BN_CLICKED)enableFields(h,true);
            return TRUE;
        case IDCANCEL:
            if(e->task.valid()) jobs.push_back({0,std::move(e->task)});
            EndDialog(h,IDCANCEL);return TRUE;
        case DELETE_ACCOUNT:
            if (MessageBoxW(h,preferences.forAccount(e->data.value("id","")).key.empty()?L"从本机移除此账号？":
                L"移除此账号也会删除本机提交签名密钥，且无法通过账号备份恢复。确定移除？",
                L"MyGitHub",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES) {
                try {
                    auto updated=preferences;
                    if(updated.git.erase(e->data.at("id").get<std::string>())) {
                        updated.save(settingsFolder(),preferences);
                        preferences=std::move(updated);
                    }
                    if(!e->data.contains("sshRepo")) {
                        std::filesystem::remove(vault::file(e->data,placesFolder()));
                        places.erase(e->data.value("id",""));
                    }
                    std::filesystem::remove(vault::file(e->data,vault::root().parent_path()/L"local-repositories"));
                    std::filesystem::remove(vault::file(e->data));
                    EndDialog(h,DELETE_ACCOUNT);
                } catch (...) {set(h,INFO,L"无法删除本机凭据");}
            }
            return TRUE;
        case IDOK: case TEST_BUTTON: case AUTH_VERIFY: case DEVICE_LOGIN: case OAUTH_LOGIN: {
            if(e->task.valid()) return TRUE;
            int m=compact?0:accountRoute(h);
            if(m<0 || m>2)return TRUE;
            auto port=m?GetDlgItemInt(h,PORT_INPUT,nullptr,FALSE):0;
            if(m && (text(h,SERVER).empty() || !port || port>65535)) {
                set(h,INFO,L"请填写代理主机和有效端口（1–65535）。");return TRUE;
            }
            Json route={{"mode",m==1?"http":m==2?"socks5":"direct"},{"port",port},
                {"host",m?readField(h,SERVER):""},{"user",m?readField(h,USER_INPUT):""},
                {"password",m?readField(h,PASS_INPUT):""}};
            e->save=action==IDOK;
            if(action==TEST_BUTTON) {
                set(h,INFO,L"正在测试到 GitHub API 的连接…");enableFields(h,false);
                e->task=request(std::move(route),{{"op","routeCheck"}});
                SetTimer(h,2,75,nullptr);return TRUE;
            }
            auto& p=e->data;
            if(IsDlgButtonChecked(h,SSH_MODE)==BST_CHECKED){
                if(action==OAUTH_LOGIN || action==DEVICE_LOGIN)return TRUE;
                p.erase("token");p.erase("client");
                p["sshRepo"]=readField(h,SSH_REPO);p["sshPass"]=readField(h,SSH_PHRASE);
            } else {
                for(auto name:{"sshRepo","sshKey","sshCert","sshPass"})p.erase(name);
                if(!compact)p["token"]=readField(h,TOKEN_INPUT);
            }
            if(!compact)rememberListener(p,e->assigned,route);
            p.update(route);
            p["group"]=compact?"":readField(h,PROFILE_GROUP);
            p["note"]=compact?"":readField(h,PROFILE_NOTE);
            if(e->save && e->index>=0 && !e->restoring) {
                auto updated=accounts.at(e->index);
                updated["group"]=p.at("group");updated["note"]=p.at("note");
                if(p==updated) {
                    try {vault::save(updated);EndDialog(h,IDOK);}
                    catch(...) {set(h,INFO,L"无法保存分组与备注");}
                    return TRUE;
                }
            }
            if(action==OAUTH_LOGIN || action==DEVICE_LOGIN) {
                DeviceFlow flow;
                flow.automatic=action==OAUTH_LOGIN;
                flow.full=IsDlgButtonChecked(h,WEB_SCOPE)==BST_CHECKED;
                flow.notices=IsDlgButtonChecked(h,NOTICE_SCOPE)==BST_CHECKED;
                flow.web=flow.automatic && !mygh::exchangeOrigin().empty();
                flow.client=compact && e->setup?readField(h,OAUTH_FIELD):loginClient(p);
                flow.route=std::move(route);
                if(flow.web) {
                    auto start=mygh::execute(flow.route,{{"op","browserStart"},{"privateRepos",flow.full},{"notifications",flow.notices}});
                    if(!start.value("ok",false)){set(h,INFO,wide(start.value("error","")));return TRUE;}
                    flow.service=mygh::exchangeOrigin();
                    flow.session=start.at("session").get<std::string>();
                    flow.url=start.at("url").get<std::string>();
                }
                if(DialogBoxParamW(app,MAKEINTRESOURCEW(flow.web?WEB_DIALOG:DEVICE_DIALOG),h,deviceProc,(LPARAM)&flow)!=IDOK)return TRUE;
                p["token"]=flow.token;p["client"]=flow.client;
                set(h,TOKEN_INPUT,wide(flow.token));e->save=true;
            }
            set(h,INFO,L"正在连接 GitHub…");enableFields(h,false);
            e->task=request(p,{{"op","check"}});
            SetTimer(h,2,75,nullptr);
            return TRUE;
        }}
    }
    if(msg==WM_TIMER && e->task.valid() && e->task.wait_for(0s)==std::future_status::ready) {
        KillTimer(h,2);enableFields(h,true);
        auto r=e->task.get();
        if(std::exchange(e->assigning,false)) {
            if(!r.value("ok",false))set(h,INFO,wide(r.value("error","分配失败")));
            else {
                e->assigned=r.at("route");fillRoute(h,e->assigned,true);enableFields(h,true);
                set(h,INFO,L"已填入 "+routeName(e->assigned)+L" · 127.0.0.1:"+std::to_wstring(e->assigned.value("port",0))+
                    L"。可先测试网络，确认保存后生效。");
                try {saveApiPort(r.at("apiPort").get<int>());}
                catch(...) {set(h,INFO,L"已填入代理，但未能记住 API 端口，请检查本机设置。");}
            }
            return TRUE;
        }
        if(!r.value("ok",false)) {set(h,INFO,wide(r.value("error","")));return TRUE;}
        auto who=r.contains("login")?L"已验证  "+wide(r.value("login","")):std::wstring(L"已连通 GitHub API");
        set(h,INFO,who+L"  ·  "+std::to_wstring(r.value("ms",0))+L" ms");
        if(e->save) {
            if(e->restoring && e->data.at("id")!=r.at("id")) {
                set(h,INFO,L"验证结果与备份账号不同，未保存。请检查备份或重新添加账号。");
                return TRUE;
            }
            if(e->index>=0 && accounts.at(e->index).at("id")!=r.at("id")) {
                set(h,INFO,L"登录的账号与正在编辑的账号不同。请在 GitHub 官网切换账号，或单独添加新账号。");
                return TRUE;
            }
            for(int i=0;i<(int)accounts.size();++i) if(i!=e->index && accounts[i]["id"]==r["id"]) {
                set(h,INFO,L"账号已存在，请切换到该账号编辑");return TRUE;
            }
            e->data["id"]=r["id"];e->data["login"]=r["login"];
            try {vault::save(e->data);EndDialog(h,IDOK);}
            catch (...) {set(h,INFO,L"无法安全保存本机凭据");}
        }
        return TRUE;
    }
    return FALSE;
}

INT_PTR editAccount(HWND owner,Editor& editor) {
    if(editor.quick && editor.index<0) {
        auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(SIGNIN_DIALOG),owner,editProc,(LPARAM)&editor);
        if(result!=ACCOUNT_MORE)return result;
    }
    return DialogBoxParamW(app,MAKEINTRESOURCEW(ACCOUNT),owner,editProc,(LPARAM)&editor);
}
#include "webdav.inc"
struct Import {
    BackupKey key;
    std::string bytes;
    std::vector<Json> available;
    Json selectedProfile;
};
INT_PTR CALLBACK restoreProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        styleDialog(h);
        SetWindowLongPtrW(h,DWLP_USER,l);
        auto& key=reinterpret_cast<Import*>(l)->key;
        key.init(h,PASS_INPUT);
        if(!key.saved.empty())PostMessageW(h,WM_COMMAND,IDOK,0);
        enabled(h,ACCOUNTS,false);
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK)return FALSE;
    auto& state=*reinterpret_cast<Import*>(GetWindowLongPtrW(h,DWLP_USER));
    if(!state.available.empty()) {
        auto index=send(h,ACCOUNTS,CB_GETCURSEL);
        if(index>=0 && static_cast<size_t>(index)<state.available.size()) {
            state.selectedProfile=state.available.at(static_cast<size_t>(index));
            EndDialog(h,IDOK);
        }
        return TRUE;
    }
    std::string pw;
    if(!state.key.take(h,PASS_INPUT,pw))return TRUE;
    set(h,PASS_INPUT,L"");
    try {
        auto profiles=mygh::readBackup(state.bytes,pw);
        state.key.remember(h,pw);
        SecureZeroMemory(pw.data(),pw.size());
        for(auto& p:profiles) {
            if(std::any_of(accounts.begin(),accounts.end(),[&](auto& a){return a.at("id")==p.at("id");}))continue;
            auto name=wide(display(p)+" · "+p.value("mode","direct"));
            if(send(h,ACCOUNTS,CB_ADDSTRING,0,LPARAM(name.c_str()))!=LRESULT(state.available.size())) {
                state.available.clear();send(h,ACCOUNTS,CB_RESETCONTENT);
                set(h,INFO,L"无法列出全部档案，请重新解密。");return TRUE;
            }
            state.available.push_back(std::move(p));
        }
        if(state.available.empty()){set(h,INFO,L"所有档案均已存在");return TRUE;}
        enabled(h,PASS_INPUT,false);enabled(h,ACCOUNTS,true);
        send(h,ACCOUNTS,CB_SETCURSEL,0);set(h,IDOK,L"核对档案");set(h,INFO,L"已跳过本机已有的账号");
    } catch(...) {
        state.available.clear();send(h,ACCOUNTS,CB_RESETCONTENT);
        SecureZeroMemory(pw.data(),pw.size());
        state.key.failed(h,PASS_INPUT);set(h,INFO,L"密码错误或备份无效，请重新输入。已记住的密码保持不变。");
    }
    return TRUE;
}
void resetCompletion(HWND h);
void dismissCompareSearch(HWND h);
void focusCompareSearch(HWND h);
void reset(HWND h) {
    resetCompletion(h);
    dismissCompareSearch(h);
    waitingForReadme=false;
    ++generation;
    send(h,ITEMS,LB_RESETCONTENT);
    rows=Json::array();
    detail(h,"");
    set(h,FIND_TERM,L"");
    arrange(h);
}
void refresh(HWND h,bool deferRequest=false) {
    reset(h);
    syncToolbar(h);
    enabled(h,OPEN_ROW,false);
    InvalidateRect(GetDlgItem(h,WORKBENCH),nullptr,TRUE);
    enabled(h,BACK_BUTTON,history.size()>1);
    enabled(h,EDIT_ACCOUNT,selected>=0);enabled(h,AUTHORIZE,selected>=0 && !accounts.at(selected).contains("sshRepo"));
    enabled(h,EXPORT_ZIP,!accounts.empty());
    bool ssh=selected>=0 && accounts.at(selected).contains("sshRepo");
    for(int i=NAV+1;i<NAV+5;++i)enabled(h,i,!ssh);
    enabled(h,WORKBENCH,!ssh && selected>=0);
    enabled(h,QUERY,!ssh);enabled(h,SEARCH,!ssh);
    set(h,NAV,ssh?L"SSH 分支":L"我的仓库");
    if(selected<0) {
        set(h,HEADING,L"连接 GitHub");
        set(h,STATUS,L"");
        return;
    }
    auto& p=accounts.at(selected);
    auto q=history.back();
    if(q.value("op","")=="home") {
        set(h,HEADING,L"我的工作");
        show(h,dashboard(p));arrange(h);return;
    }
    if(q.value("op","")=="repo")q["pinned"]=pinned(p,q.value("repo",""));
    std::wstring title=nav>=NAV && nav<NAV+5 ? titles[nav-NAV] : nav==WORKBENCH?L"我的工作":L"搜索";
    if(p.contains("sshRepo")) title=wide(display(p)+" · 分支");
    if(q.contains("repo")) title=wide(q.at("repo").get<std::string>()+
        (q.contains("number")?"  #"+q.value("number",""):"")+(q.contains("ref")?"  ·  "+q.value("ref",""):"")+
        (q.contains("path")?" / "+q.value("path",""):""));
    set(h,HEADING,title);
    if(deferRequest)return;
    set(h,STATUS,L"正在加载…");
    if(jobs.size()>=6){set(h,STATUS,L"请求较多，请稍后刷新");return;}
    jobs.push_back({generation,request(p,q)});
}
void remember(HWND h) {
    if(localMode || selected<0 || history.empty())return;
    if(!rows.empty()) {
        history.back()["cursor"]=static_cast<int>(send(h,ITEMS,LB_GETCURSEL));
        history.back()["first"]=static_cast<int>(send(h,ITEMS,LB_GETTOPINDEX));
    }
    auto& state=workspaces[accounts.at(selected).at("id").get<std::string>()];
    state.tab=nav;
    state.screens[nav]=history;
}
void home(HWND h,int id,Json query) {
    nav=id;
    for(int i=NAV;i<NAV+5;++i) InvalidateRect(GetDlgItem(h,i),nullptr,TRUE);
    history={std::move(query)};refresh(h);
}
#include "library.inc"
void clearBranchPulls();
void rememberAccount(HWND h,int i,const Json& checkout=nullptr) {
    try {
        bool save=preferences.reopenRepository && !optionsUnavailable && checkout.is_object() &&
            repoLibrary.lastOpened(checkout.value("path",""));
        vault::rememberSelection(i<0?"":profileId(i),sessionFolder(),save?checkout:Json(nullptr));
    }
    catch(...) {MessageBoxW(h,L"无法记住本次选择。请检查本机存储。",L"MyGitHub",MB_ICONWARNING);}
}
void retireFetch(HWND h);
void forgetHistory(HWND h);
void selectAccount(HWND h,int i,bool persist=true,const Json& reopening=nullptr) {
    retireFetch(h);
    forgetHistory(h);
    clearBranchPulls();
    imageReview.replace(h);
    localMode=false;selected=i;
#ifndef MYGH_SCREEN_FIXTURE
    if(persist)rememberAccount(h,i);
#endif
    loadRecent();
    send(h,HEADING,WM_SETFONT,(WPARAM)uiFonts(h).heading,TRUE);
    enabled(h,RELOAD,true);
    set(h,ACCOUNTS,i<0?L"登录与设置":wide(display(accounts[i])));
    set(h,QUERY,L"");
    if(i>=0) {
        auto& state=workspaces[accounts.at(i).at("id").get<std::string>()];
        if(!state.screens[state.tab].empty()) {
            nav=state.tab;
            history=state.screens[nav];
            if(nav==SEARCH)set(h,QUERY,wide(history.front().value("query","")));
            for(int n=NAV;n<NAV+5;++n)InvalidateRect(GetDlgItem(h,n),nullptr,TRUE);
            refresh(h);return;
        }
    }
    if(i>=0 && accounts[i].contains("sshRepo") && reopening.is_object() && repoLibrary.lastOpened(reopening.value("path",""))) {
        nav=NAV;history={Json{{"op","repos"}}};refresh(h,true);return;
    }
    if(i>=0 && !accounts[i].contains("sshRepo"))home(h,WORKBENCH,{{"op","home"}});
    else home(h,NAV,{{"op","repos"}});
}
#include "compose.inc"
void selectItem(HWND h,bool open) {
    waitingForReadme=false;
    auto i=send(h,ITEMS,LB_GETCURSEL);
    if(i<0 || (size_t)i>=rows.size())return;
    auto& row=rows.at(static_cast<size_t>(i));
    enabled(h,OPEN_ROW,!row.at("next").is_null());
    if(open && !row.at("next").is_null()) {
        auto op=row.at("next").value("op","");
        if(op=="pin") {
            if(savePlace(h,accounts.at(selected),row.at("next").value("repo",""),true))refresh(h);
        } else if(op=="asset")saveAsset(h,row.at("next"));
        else if(op=="compose" || op=="mutate") {
            Editor e;e.data=row.at("next");
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(COMPOSE),h,composeProc,(LPARAM)&e)==IDOK && op=="mutate") {
                auto action=e.data.value("action","");
                if(action=="read")history.back().erase("thread");
                if((action=="cancel" || action=="rerun" || action=="dispatch") && history.size()>1)history.pop_back();
                refresh(h);
            }
        } else {
            remember(h);
            if((op=="issues" || op=="pulls" || op=="inbox") && op==history.back().value("op","") && !row.at("next").contains("page"))
                while(!history.empty() && history.back().value("op","")==op)history.pop_back();
            history.push_back(row.at("next"));refresh(h);
        }
    } else detail(h,row.value("title","")+"\n\n"+row.value("detail","")+
        (row.at("next").is_null()?"":"\n\n双击或选择「打开」继续浏览"));
}
void show(HWND h,const Json& r) {
    if(!r.value("ok",false)){set(h,STATUS,wide(r.value("error","")));return;}
    auto& p=accounts.at(selected);
    auto status=wide(display(p)+"   ·   "+p.value("mode","direct")+"   ·   "+std::to_string(r.value("ms",0))+" ms");
    if(r.contains("text")) {
        reader.open(h,r); set(h,STATUS,status+(r.value("verified",false)?L"   ·   Git 校验通过":L"   ·   任务日志"));return;
    }
    if(r.contains("viewedHead")) {
        for(auto it=history.rbegin();it!=history.rend();++it) {
            if(it->value("op","")=="diff")continue;
            if(it->value("op","")=="pull" && it->at("repo")==history.back().at("repo") &&
               it->at("number")==history.back().at("number"))(*it)["viewedHead"]=r.at("viewedHead");
            break;
        }
    }
    if(history.back().value("op","")=="repo") {
        history.back()["ref"]=r.value("ref","");
#ifndef MYGH_SCREEN_FIXTURE
        if(!savePlace(h,p,history.back().value("repo",""),false))status+=L" · 未保存最近访问";
#endif
    }
    syncToolbar(h);
    rows=r.at("rows");
    for(const auto& row:rows) send(h,ITEMS,LB_ADDSTRING,0,(LPARAM)wide(row.value("title","")).c_str());
    if(!rows.empty()) {
        int last=static_cast<int>(rows.size())-1;
        send(h,ITEMS,LB_SETCURSEL,std::clamp(history.back().value("cursor",0),0,last));
        send(h,ITEMS,LB_SETTOPINDEX,std::clamp(history.back().value("first",0),0,last));
        selectItem(h,false);
    }
    else detail(h,"暂无内容");
    if(r.contains("preview")) {
        waitingForReadme=true;
        jobs.push_back({generation,request(p,r.at("preview")),true});
    }
    if(history.back().value("op","")=="home")status=wide(display(p)+"   ·   本机工作台");
    set(h,STATUS,status);
}
constexpr const char* sections[]={"repo","files","issues","pulls","actions","releases","repoTools"};
int overviewIndex() {
    if(localMode || history.empty() || selected<0 || reader.active)return -1;
    auto& page=history.back();
    auto op=page.value("op","");
    if(std::find(std::begin(sections),std::end(sections),op)==std::end(sections))return -1;
    for(int i=static_cast<int>(history.size())-1;i>=0;--i)
        if(history[i].value("op","")=="repo" && history[i].value("repo","")==page.value("repo",""))return i;
    return -1;
}
int splitPercent=32,splitStart=0,splitWidth=1;
RECT divider{},fileDivider{};
void syncToolbar(HWND h) {
    if(localMode || selected<0 || history.empty())return;
    const auto& page=history.back();
    set(h,REPOSITORY,wide(page.value("repo","GitHub 工作台")));
    int index=overviewIndex();
    set(h,BRANCH_PICK,index<0?L"在线浏览":wide(history.at(index).value("ref","默认分支")));
    enabled(h,BRANCH_PICK,index>=0);
    set(h,RELOAD,L"在线数据");
}
struct LineChoice {
    std::string preview;
    std::vector<int> keys;
    int total;
    bool staged;
};
struct LocalView {
    struct Suggestion {
        int button,command,icon;
        std::wstring title,subtitle,caption;
        std::string compareUrl{};
    };
    std::vector<Suggestion> suggestions;
    Json worktrees=Json::array();
    bool showTrees=false;
    int syncIcon=RELOAD;
    bool syncMenu=false;
    long long lastFetched=0;
    std::wstring fetchLabel(bool absolute=false) const;
    int filesWidth=250,selection=0;
    bool expanded=false,more=false,detached=false;
    bool splitDiff=false,findDiff=false;
    prefs::Filters filters{};
    prefs::DiffPage diffPage() const {return stash?prefs::stashDiff:localLog?prefs::historyDiff:prefs::changesDiff;}
    bool ignoreWhitespace() const {return filters[diffPage()];}
    int historyBottom=0,subjectExtra=0;
    bool readingCommit() const {return localMode && localLog && expanded && !commits.multiple() && !rows.empty();}
    Json files=Json::array(),stashes=Json::array(),undo;
    Json mergeState;
    bool merging() const {return localMode && !localLog && mergeState.is_object();}
    bool canContinue() const {return merging() && !mergeState.contains("blocked");}
    bool externalRebase() const {return merging() && mergeState.value("externalRebase",false);}
    bool externalPick() const {return merging() && mergeState.value("externalPick",false);}
    bool externalSequence() const {return externalPick() || externalRebase();}
    const char* stepKey() const {return externalPick()?"pickState":"rebaseState";}
    const Json& externalStep() const {return mergeState.at(stepKey());}
    const wchar_t* overviewTitle() const {return externalPick()?L"拣选详情":externalRebase()?L"变基详情":L"合并详情";}
    std::wstring operationProgress() const {
        if(!canContinue())return externalPick()?L"拣选进行中":L"变基进行中";
        const auto& step=externalStep();
        if(externalPick())return step.value("sequence",false)?
            L"拣选  ·  剩余 "+std::to_wstring(step.value("total",0))+L" 项":L"正在拣选";
        return L"变基  "+std::to_wstring(step.value("position",0))+L" / "+std::to_wstring(step.value("total",0));
    }
    int remaining() const {return merging()?mergeState.value("remaining",0):0;}
    bool stash=false;
    std::string compare,compareHead,mergeStatus,amendSha;
    bool incoming=false,compareRemote=false,choosing=false,canCompare=false;
    bool choosingBranch() const {return localMode && localLog && choosing;}
    size_t ahead=0,behind=0;
    bool comparing() const {return localMode && localLog && !compare.empty();}
    bool mergeOffer() const {return !detached && comparing() && incoming && behind>0;}
    Json historyRequest() const {
        return {{"op","history"},{"attribution",true},{"compare",compare},{"incoming",incoming},{"compareRemote",compareRemote}};
    }
    void clearCompare() {
        compare.clear();compareHead.clear();mergeStatus.clear();incoming=false;compareRemote=false;ahead=behind=0;
    }
    std::wstring syncTitle,tagTitle;
    struct CommitSelection {
        std::set<int> rows;
        int anchor=-1;
        bool multiple() const {return rows.size()>1;}
        bool contiguous() const {return !multiple() || size_t(*rows.rbegin()-*rows.begin()+1)==rows.size();}
        bool contains(int i) const {return multiple() && rows.contains(i);}
    } commits;
    struct Summary {
        std::string sha;
        Json rangeInfo;
        std::set<std::string> excluded,extras;
        int highlightGroup=0;
        bool marked(const Json& row,bool picked) const {
            if(!highlightGroup || !rangeInfo.is_object())return false;
            const auto& id=row.at("sha").get_ref<const std::string&>();
            if(highlightGroup==LOG_EXCLUDED)return excluded.contains(id);
            return picked?!excluded.contains(id):extras.contains(id);
        }
        std::wstring author,when,title;
        Json totals,file,people;
        bool calculated=false;
    } summary;
    std::map<std::string,Json> byCommit;
    std::set<std::string> tagNames;
    Json pendingTags=Json::object();
    bool pendingTag(const Json& tag) const {
        auto it=pendingTags.find(tag.at("name").get_ref<const std::string&>());
        return it!=pendingTags.end() && it->at("target")==tag.at("target");
    }
    size_t pendingCount(const Json& tags) const {
        return std::count_if(tags.begin(),tags.end(),[&](const Json& tag){return pendingTag(tag);});
    }
    void addTag(const Json& tag) {
        auto& group=byCommit[tag.at("sha").get<std::string>()];
        if(group.is_null() || group.back().at("name")<tag.at("name"))group.push_back(tag);
        else group.insert(std::lower_bound(group.begin(),group.end(),tag,
            [](const Json& a,const Json& b){return a.at("name")<b.at("name");}),tag);
        tagNames.insert(tag.at("name").get<std::string>());
    }
    void removeTag(const std::string& sha,const std::string& name) {
        auto group=byCommit.find(sha);
        if(group==byCommit.end())return;
        auto& tags=group->second;
        for(auto it=tags.begin();it!=tags.end();++it)if(it->at("name")==name) {
            tags.erase(it);break;
        }
        if(tags.empty())byCommit.erase(group);
        tagNames.erase(name);
    }
    const Json* commitTags(const Json& row) const {
        auto group=byCommit.find(row.value("sha",""));
        return group==byCommit.end() || group->second.empty()?nullptr:&group->second;
    }
    std::wstring tagLabel(const Json& row) const {
        auto tags=commitTags(row);
        if(!tags)return {};
        auto label=wide(tags->front().value("name",""));
        if(tags->size()>1)label+=L"  +"+std::to_wstring(tags->size()-1);
        return label;
    }
    std::wstring author;
    bool emailWarning=false;
    std::map<std::string,bool> choices;
    // Only parts may be used to construct a commit. A second, unstaged
    // version of the same path has independent staging-only checkmarks.
    std::map<std::string,LineChoice> parts,toStage;
    bool mixed=false,longSummary=false,signOff=false,allowEmpty=false,pushAfterCommit=false;
    bool showSummaryHint() const {return longSummary && preferences.warnLongSummary(settingsOwner());}
    void clearChoices(){choices.clear();parts.clear();toStage.clear();mixed=false;}
    bool selectable(const Json& row) const {
        return !merging() && !row.value("lfsRaw",false) && !row.value("moduleOnly",false) && (!row.value("partial",false) || row.value("staged",false)) && row.value("kind","")!="冲突";
    }
    bool chosen(const Json& row) const {return row.value("included",false);}
} localView;
#include "formatting.inc"
std::wstring LocalView::fetchLabel(bool absolute) const {
    if(!lastFetched)return L"暂无抓取记录";
    Json row={{"time",lastFetched}};
    return L"上次抓取  "+(absolute?commitTime(row):relativeTime(row));
}
#include "attribution.inc"
#include "history_drag.inc"
#include "change_filter.inc"
int tagWidth(HWND h,HDC dc,const std::wstring& value);
#include "sync.inc"
#include "clone_progress.inc"
#include "fetch_progress.inc"
#include "branch_progress.inc"
#include "history_notice.inc"
#include "commit_links.inc"
#include "layout.inc"
#include "list_tips.inc"
bool canDiscardLines();
void refreshStageControls(HWND h);
void togglePatchGroup(HWND,int);
void discardPatchLines(HWND,const std::vector<int>&);
bool paintBranchBadge(HWND,HDC,RECT&,int,bool);
void drawBranchBadge(HWND,const DRAWITEMSTRUCT&,bool,bool);
void paintCommitCaption(HWND,HDC,RECT,COLORREF);
#include "theme.inc"
#include "diff_header.inc"
#include "commit_button.inc"
#include "module_preview.inc"
#include "diff_panel.inc"
#include "filter_panel.inc"
#include "whitespace_hint.inc"
void updateBodyScroll(HWND h,int id=LOCAL_BODY);
#include "shortcuts.inc"
void toggleCommitSpelling(HWND h);
void manageCommitDictionary(HWND h);
#include "desktop.inc"
#include "repository_drop.inc"
#include "clean_pull.inc"
#include "sync_panel.inc"
#include "fetch_notice.inc"
#include "history_notice_view.inc"
#include "conflict_notice.inc"
#include "fetch_progress_view.inc"
#include "branch_progress_view.inc"
#include "compare_search.inc"
#include "completion.inc"
#include "draft_edits.inc"
#include "commit_spelling.inc"
#include "credit_picker.inc"
#include "change_input.inc"
#include "history_input.inc"
#include "button_tips.inc"
#include "line_input.inc"
#include "account_repositories.inc"
#include "preferences.inc"
#include "repository_settings.inc"
#include "fullscreen_view.inc"
#include "workspace_zoom_view.inc"
#include "shortcut_view.inc"
#include "focus_refresh.inc"
#include "automatic_fetch.inc"

void updateBodyScroll(HWND h,int id) {
    auto body=GetDlgItem(h,id);
    RECT r{};GetClientRect(body,&r);
    if(!r.bottom)return;
    auto dc=GetDC(body);auto previous=SelectObject(dc,(HFONT)send(h,id,WM_GETFONT));
    TEXTMETRICW metrics{};GetTextMetricsW(dc,&metrics);
    SelectObject(dc,previous);ReleaseDC(body,dc);
    if(!metrics.tmHeight)return;
    int lines=int(send(h,id,EM_GETLINECOUNT));
    bool needed=lines>r.bottom/metrics.tmHeight;
    if(needed!=bool(GetWindowLongPtrW(body,GWL_STYLE)&WS_VSCROLL))ShowScrollBar(body,SB_VERT,needed);
}
LRESULT CALLBACK keyProc(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    auto h=GetParent(item);
    int id=GetDlgCtrlID(item);
    if(id==EMPTY_ACTION || id==EMPTY_PR_MORE || id==EMPTY_PR_CHOICES) {
        if(auto result=cleanPull.input(h,item,id,msg,w,l))return *result;
    }
    if((id==LOG_MESSAGE || id==LOG_SUBJECT) && commitLinks.field(id).input(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):msg==WM_SETCURSOR?TRUE:0;
    if((id==DIFF_NOTICE || id==DIFF_CONTEXT) && PatchView::noticeKey(item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==PATCH_VIEW && patchView.lineDrag.active() && dragLineInput(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==PATCH_VIEW && patchView.transition.handle(item,msg,w))return TRUE;
    if(localMode && patchView.reviewKey(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if((id==FULLSCREEN_HINT || id==ZOOM_HINT || id==COMMIT_HELP) && msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==WM_GETDLGCODE || msg==WM_KEYDOWN) {
        if(auto command=WorkspaceZoom::shortcut(w)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            PostMessageW(h,WM_COMMAND,command,0);
            return 0;
        }
    }
    if(id==VIEW_FULLSCREEN && msg==WM_LBUTTONDOWN)titleBar.priorFocus=GetFocus();
    if((msg==WM_KEYDOWN || msg==WM_GETDLGCODE) && FullScreen::shortcut(w)) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,VIEW_FULLSCREEN,0);
        return 0;
    }
    if((id==LOG_INCLUDED || id==LOG_EXCLUDED) &&
       (msg==WM_MOUSEMOVE || msg==WM_MOUSELEAVE || msg==WM_SETFOCUS || msg==WM_KILLFOCUS)) {
        auto& active=localView.summary.highlightGroup;
        int next=active;
        if(msg==WM_MOUSEMOVE || msg==WM_SETFOCUS)next=id;
        else if(active==id) {
            auto other=msg==WM_MOUSELEAVE?GetFocus():hovered;
            next=other && GetParent(other)==h?GetDlgCtrlID(other):0;
            if(next!=LOG_INCLUDED && next!=LOG_EXCLUDED)next=0;
        }
        if(next!=active){active=next;InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);}
    }
    if((msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN) && id!=DIFF_OPTIONS && diffPanel.open())diffPanel.close(false);
    if(titleBar.enabled && (TitleBar::control(id) || TitleBar::menu(id) || id==ACCOUNTS) &&
       msg==WM_NCHITTEST && TitleBar::topGrip(h,TitleBar::point(h,l)))return HTTRANSPARENT;
    if(msg==WM_NCHITTEST && localMode && (id==BRANCH_PICK || id==RELOAD || id==SYNC_MORE || id==WORKTREE_PICK) &&
       panes.toolbarGrip(TitleBar::point(h,l)))return HTTRANSPARENT;
    if(filterButton(id) && workspaceButtonInput(h,item,id,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(localMode && !localLog && !localView.stash && changeList.open &&
       ((id==CF_OPTIONS && (w==VK_DOWN || w==VK_UP)) ||
        (id==CF_QUERY && w==VK_DOWN && GetKeyState(VK_MENU)<0))) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) {
            if(!(l&(1L<<30)))SendMessageW(h,WM_COMMAND,CF_OPTIONS,0);
            return 0;
        }
    }
    if(localMode && id==COMMIT_OPTIONS && (w==VK_RETURN || w==VK_DOWN || w==VK_UP)) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) {
            if(!(l&(1L<<30)))send(h,id,BM_CLICK);
            return 0;
        }
    }
    if(localMode && localView.syncMenu && (id==RELOAD || id==SYNC_MORE) &&
       (w==VK_DOWN || w==VK_UP || (id==SYNC_MORE && w==VK_RETURN))) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) {
            if(!(l&(1L<<30))) {
                if(fetching.visible() && w==VK_RETURN)fetching.stop(h);
                else syncPanel.toggle(h,w==VK_UP);
            }
            return 0;
        }
    }
    if(localMode && (id==BRANCH_BADGE || id==BRANCH_PICK) && branchBadgeInput(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(TitleBar::control(id)) {
        if(msg==WM_LBUTTONDOWN)titleBar.priorFocus=GetFocus();
        if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_ARROW));return TRUE;}
    }
    if(titleBar.input(h,id,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(cloning.job) {
        // The workspace is hidden. Its accelerators must not change a draft,
        // resize a pane or queue another operation behind the progress view.
        if((id==CLONE_CANCEL || id==CLONE_RETRY) && w==VK_RETURN) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(msg==WM_KEYDOWN) {
                if(!(l&(1L<<30)) && IsWindowEnabled(item))SendMessageW(item,BM_CLICK,0,0);
                return 0;
            }
        }
        if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN || msg==WM_GETDLGCODE || msg==WM_SETFOCUS)
            return DefSubclassProc(item,msg,w,l);
    }
    if(localMode && msg==WM_CHAR && w==7 && !completion.composing)return 0;
    if(localMode && (msg==WM_GETDLGCODE || msg==WM_KEYDOWN) && !completion.composing &&
       (w=='1' || w=='2' || w=='G') && GetKeyState(VK_CONTROL)<0 &&
       GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(!(l&(1L<<30)))desktop.navigateSection(h,w=='G'?LOCAL_SUMMARY:w=='1'?LOCAL_CHANGES:LOCAL_HISTORY);
        return 0;
    }
    bool conflict=id==CONFLICT_NOTICE || id==CONFLICT_REVIEW;
    if((conflict || id==HISTORY_NOTICE || HistoryNotice::button(id)) && noticeTip(h,item,msg,w,l,conflict))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==CONFLICT_REVIEW && noticeBar()==NoticeBar::conflict) {
        if(msg==WM_SETCURSOR && IsWindowEnabled(item)){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
        if(w==VK_RETURN || w==VK_ESCAPE) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(msg==WM_KEYDOWN) {
                if(!(l&(1L<<30))) {
                    if(w==VK_ESCAPE)SetFocus(GetDlgItem(h,ITEMS));
                    else send(h,CONFLICT_REVIEW,BM_CLICK);
                }
                return 0;
            }
        }
    }
    if(historyNotice.visible() && HistoryNotice::button(id) && (w==VK_RETURN || w==VK_ESCAPE)) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN) {
            if(!(l&(1L<<30)))historyNotice.invoke(h,w==VK_ESCAPE?HISTORY_DISMISS:id);
            return 0;
        }
    }
    if(fetchNotice.visible() && FetchNotice::button(id) && (w==VK_RETURN || w==VK_ESCAPE)) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN) {
            if(!(l&(1L<<30)))fetchNotice.invoke(h,w==VK_ESCAPE?FETCH_DISMISS:id);
            return 0;
        }
    }
    if(msg==WM_CHAR && w==3 && localMode && GetKeyState(VK_CONTROL)<0 &&
       GetKeyState(VK_SHIFT)<0 && GetKeyState(VK_MENU)>=0)return 0;
    if(msg==WM_KEYDOWN || msg==WM_GETDLGCODE) {
        int command=0;
        if(ShortcutGuide::pressed(w))command=SHORTCUT_GUIDE;
        else if(localMode && GetKeyState(VK_CONTROL)<0 && GetKeyState(VK_SHIFT)<0 && GetKeyState(VK_MENU)>=0) {
            if(w=='C')command=BRANCH_COMPARE_WEB;
            // Never turn an editing keystroke into a whole-worktree operation.
            if(w==VK_BACK && !workspaceInput(id) && id!=COMPARE_QUERY && id!=DETAIL && fileList(ITEMS) &&
               !localView.merging() && !localView.detached && !rows.empty() && !desktop.busy())command=DISCARD_ALL;
        }
        if(command) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,command,0);
            return 0;
        }
    }
    // TranslateMessage can deliver a line feed after Ctrl+Enter. A submit
    // shortcut must not insert a newline into the description.
    if(msg==WM_CHAR && w==L'\n' && (id==LOCAL_SUMMARY || id==LOCAL_BODY) && GetKeyState(VK_CONTROL)<0)return 0;
    if(completion.input(h,id,msg,w,l) || spelling.input(h,id,msg,w,l) || commitButton.input(h,item,id,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if((id==COMPARE_QUERY || id==PICKER_LIST || id==COMPARE_END) && compareSearch.input(h,item,id,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==ITEMS && (historyDrag.mode!=HistoryDrag::Idle || (localMode && localLog)) && historyDrag.input(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if((id==LOG_ACTIONS || id==LOG_EXPAND || id==LOG_COPY || id==LOG_TAGS || id==LOG_PEOPLE) &&
       workspaceButtonInput(h,item,id,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==DIFF_COPY && DiffHeader::input(h,item,msg,w,l,listTips))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if((id==ITEMS || id==LOG_FILES) && fileList(id)) {
        if(msg==WM_CHAR && w==3)return 0;
        if(auto command=pathCopyKey(msg,w)) {
            if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
            if(!(l&(1L<<30)))EditSelection::read(h,item).copyPath(h,command);
            return 0;
        }
    }
    if((id==ITEMS || id==LOG_FILES) && (localMode || listTips.list==item) && listTips.input(item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(workspaceInput(id) && (msg==WM_SETFOCUS || msg==WM_KILLFOCUS)) {
        auto region=inputBounds(h,item);InflateRect(&region,2,2);
        InvalidateRect(h,&region,TRUE);
    }
    if(msg==WM_SETFOCUS && !TitleBar::menu(id) && !TitleBar::control(id))panes.lastControl=id;
    if(id==PIC_VIEW && imageInput(h,item,msg,w,l))return 0;
    if(id==PATCH_VIEW && patchView.contextInput(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==PATCH_VIEW && lineInput(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):msg==WM_SETCURSOR?TRUE:0;
    if((GetWindowLongPtrW(item,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW && trackButtonHover(item,msg))return TRUE;
    if((msg==WM_GETDLGCODE || msg==WM_KEYDOWN || msg==WM_CHAR) && localMode && localLog &&
       !rows.empty() && !localView.choosing && !localView.commits.multiple() &&
       (id==ITEMS || id==LOG_EXPAND || id==LOG_MESSAGE) && GetKeyState(VK_CONTROL)>=0 &&
       GetKeyState(VK_MENU)>=0 && GetKeyState(VK_SHIFT)>=0 &&
       ((w==VK_ESCAPE && localView.expanded) || (id==ITEMS && w==VK_RETURN))) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN) {
            if(!(l&(1L<<30)))SendMessageW(h,WM_COMMAND,LOG_EXPAND,0);
            return 0;
        }
        if(msg==WM_CHAR)return 0;
    }
    if(id==ITEMS && localMode && localLog && historyInput(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(msg==WM_LBUTTONDBLCLK && fileList(id) && !(id==ITEMS && localView.merging())) {
        editClickedFile(h,id,w,l);return 0;
    }
    if(localMode && localLog && !localView.choosing && locatorKey(h,id,msg,w,l,LOG_JUMP,'J'))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(localMode && (localLog || localView.stash) && locatorKey(h,id,msg,w,l,FILE_JUMP,'L'))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(id==ITEMS && fileList(id) && changeInput(h,item,msg,w,l))
        return msg==WM_GETDLGCODE?DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l):0;
    if(localMode && !localLog && !localView.stash && !localView.merging() && id==ITEMS && msg==WM_LBUTTONDOWN && LOWORD(l)<px(h,30)) {
        auto which=SendMessageW(item,LB_ITEMFROMPOINT,0,l);
        RECT rect{};
        if(!HIWORD(which) && changeList.source(LOWORD(which))>=0 &&
           send(h,ITEMS,LB_GETITEMRECT,LOWORD(which),(LPARAM)&rect)!=LB_ERR &&
           PtInRect(&rect,POINT{short(LOWORD(l)),short(HIWORD(l))})) {
            SetFocus(item);
            if(send(h,ITEMS,LB_GETCURSEL)!=LOWORD(which)) {
                send(h,ITEMS,LB_SETCURSEL,LOWORD(which));
                desktop.command(h,ITEMS,LBN_SELCHANGE);
            }
            desktop.command(h,LOCAL_TOGGLE,0);
        }
        return 0;
    }
    bool filtering=localMode && !localLog && !localView.stash && changeList.open;
    if(filtering && msg==WM_GETDLGCODE && ((id==CF_QUERY && (w==VK_RETURN || w==VK_DOWN || w==VK_UP)) ||
       ((id==CF_QUERY || id==ITEMS || filterButton(id)) && w==VK_ESCAPE)))
        return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
    if(localView.comparing() && (id==COMPARE_BEHIND || id==COMPARE_AHEAD) && (w==VK_LEFT || w==VK_RIGHT)) {
        if(msg==WM_GETDLGCODE)return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
        if(msg==WM_KEYDOWN) {
            int next=w==VK_LEFT?COMPARE_BEHIND:COMPARE_AHEAD;
            if(!desktop.busy()){SetFocus(GetDlgItem(h,next));SendMessageW(h,WM_COMMAND,next,0);}
            return 0;
        }
    }
    if(localMode && msg==WM_GETDLGCODE && w==VK_ESCAPE && localView.findDiff && IsWindowVisible(GetDlgItem(h,DIFF_QUERY)))
        return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
    if(localMode && msg==WM_GETDLGCODE && (((id==ITEMS || id==PATCH_VIEW) && w==VK_SPACE) ||
        (w==VK_RETURN && (GetKeyState(VK_CONTROL)&0x8000))))return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
    if(msg==WM_GETDLGCODE && w==VK_RETURN && (id==QUERY || id==FIND_TERM || id==DIFF_QUERY || id==ITEMS))
        return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
    if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) {
        bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
        if(branchProgress.visible() && ctrl && (w=='B' || w=='T'))return 0;
        bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;
        if(ctrl && shift && (w=='U' || w=='Y') && GetKeyState(VK_MENU)>=0) {
            if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,w=='U' && localMode?BRANCH_UPDATE:APP_APPEARANCE,0);
            return 0;
        }
        if(ctrl && !shift && w==VK_OEM_COMMA && GetKeyState(VK_MENU)>=0) {
            if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,APP_OPTIONS,0);
            return 0;
        }
        if(ctrl && !shift && w=='N' && GetKeyState(VK_MENU)>=0) {
            if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,CREATE_REPO,0);
            return 0;
        }
        if(ctrl && shift && w=='O'){PostMessageW(h,WM_COMMAND,GIT_CLONE,0);return 0;}
        if(localMode) {
            if(ctrl && ((shift && w=='A') || (GetKeyState(VK_MENU)>=0 &&
               ((!shift && w==VK_OEM_3) || (shift && (w=='F' || w=='T' || w=='P' || w=='L')))))) {
                int command=w=='A'?(GetKeyState(VK_MENU)<0?TOOL_ONCE:TOOL_EDITOR):
                    w==VK_OEM_3?TOOL_SHELL:w=='F'?LIB_REVEAL:w=='T'?GIT_FETCH:GIT_PULL;
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,command,0);
                return 0;
            }
            if(ctrl && !shift && w==VK_BACK && !workspaceInput(id) && id!=COMPARE_QUERY && id!=PICKER_LIST && id!=DETAIL && GetKeyState(VK_MENU)>=0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,LIB_REMOVE,0);
                return 0;
            }
            if(ctrl && shift && w=='K' && GetKeyState(VK_MENU)>=0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,REPO_ACCOUNT,0);
                return 0;
            }
            if(ctrl && !shift && w=='I' && GetKeyState(VK_MENU)>=0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,FORK_ISSUE,0);
                return 0;
            }
            if(ctrl && shift && w=='G' && GetKeyState(VK_MENU)>=0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,LIB_WEB,0);
                return 0;
            }
            if(ctrl && !shift && (w=='8' || w=='9')) {
                panes.step(h,panes.active(id),w=='9'?5:-5);
                return 0;
            }
            if(ctrl && !shift && w=='L' && !localLog && !localView.stash) {
                if(!(l&(1L<<30)))desktop.filterCommand(h,CF_TOGGLE_BAR);
                return 0;
            }
            if(filtering && (id==CF_QUERY || id==ITEMS || filterButton(id)) && w==VK_ESCAPE) {
                desktop.filterCommand(h,changeList.active()?CF_CLEAR:CF_TOGGLE_BAR);
                return 0;
            }
            if(filtering && id==CF_QUERY && !ctrl && (w==VK_RETURN || w==VK_DOWN || w==VK_UP)) {
                if(!changeList.indices.empty()) {
                    SetFocus(GetDlgItem(h,ITEMS));
                    if(w!=VK_RETURN)send(h,ITEMS,WM_KEYDOWN,w,l);
                }
                return 0;
            }
            if(ctrl && !shift && w=='C' && GetKeyState(VK_MENU)>=0 && id==ITEMS && localLog && !desktop.busy()) {
                desktop.command(h,LOG_COPY,0);
                return 0;
            }
            if(IsWindowVisible(GetDlgItem(h,PATCH_VIEW))) {
                if(ctrl && !shift && w=='F'){diffCommand(h,DIFF_FIND,0);return 0;}
                if(w==VK_F3 || (id==DIFF_QUERY && w==VK_RETURN)) {
                    diffCommand(h,!localView.findDiff?DIFF_FIND:shift?DIFF_PREV:DIFF_NEXT,0);return 0;
                }
                if(w==VK_ESCAPE && localView.findDiff){diffCommand(h,DIFF_CLOSE,0);return 0;}
            }
            if(ctrl && shift && w=='W' && GetKeyState(VK_MENU)>=0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,TREE_NEW,0);
                return 0;
            }
            if(ctrl && !shift && w=='W' && GetKeyState(VK_MENU)<0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,WORKTREE_PICK,0);
                return 0;
            }
            if(ctrl && !shift && w=='P' && GetKeyState(VK_MENU)<0){
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,PR_PREVIEW,0);
                return 0;
            }
            if(ctrl && !shift && w=='B' && GetKeyState(VK_MENU)<0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,BRANCH_WEB,0);
                return 0;
            }
            if(ctrl && !shift && w=='R' && GetKeyState(VK_MENU)>=0){
                auto badge=branchPulls.current();
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,!badge?PULL_COMPARE:badge->count==1?BRANCH_PULL_WEB:BRANCH_PULLS,0);
                return 0;
            }
            if(ctrl && shift && (w=='R' || w=='D')){
                PostMessageW(h,WM_COMMAND,w=='R'?BRANCH_RENAME:BRANCH_DELETE,0);return 0;
            }
            if(ctrl && !shift && w=='P' && GetKeyState(VK_MENU)>=0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,GIT_PUSH,0);
                return 0;
            }
            if(ctrl && shift && w=='E' && GetKeyState(VK_MENU)>=0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,BRANCH_REBASE,0);
                return 0;
            }
            if(ctrl && shift && (w=='M' || w=='H' || w=='B')) {
                PostMessageW(h,WM_COMMAND,w=='M'?BRANCH_MERGE:w=='H'?BRANCH_SQUASH:LOG_COMPARE,0);return 0;
            }
            if(ctrl && !shift && w=='H' && GetKeyState(VK_MENU)<0) {
                if(!(l&(1L<<30)))PostMessageW(h,WM_COMMAND,STASH_CHOOSE,0);
                return 0;
            }
            if(ctrl && (w=='H' || (shift && w=='S'))){
                PostMessageW(h,WM_COMMAND,w=='H'?STASH_VIEW:STASH_SAVE,0);return 0;
            }
            if(ctrl && w=='N' && (GetKeyState(VK_SHIFT)&0x8000) && !desktop.task.valid()){
                createBranch(h);return 0;
            }
            if(ctrl && w==VK_RETURN && !localLog) {
                if(completion.composing || (l&(1L<<30)))return 0;
                if(!IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT)))commitButton.show(h,false);
                else PostMessageW(h,WM_COMMAND,LOCAL_COMMIT,0);
                return 0;
            }
            int action=ctrl && w=='B'?BRANCH_PICK:
                ctrl && w=='T'?REPOSITORY:
                !localLog && id==ITEMS && w==VK_SPACE?LOCAL_TOGGLE:0;
            if(action){PostMessageW(h,WM_COMMAND,action,0);return 0;}
        }
        if(!localMode && ctrl && !shift && w=='T' && !repoLibrary.paths.empty()){
            PostMessageW(h,WM_COMMAND,RECENT_LOCAL,0);return 0;
        }
        if(ctrl && w=='O'){PostMessageW(h,WM_COMMAND,LOCAL_OPEN,0);return 0;}
        if(!localMode && selected>=0 && ctrl && w=='K'){SetFocus(GetDlgItem(h,QUERY));send(h,QUERY,EM_SETSEL,0,-1);return 0;}
        if(ctrl && (w=='F' || w=='G') && reader.active) {
            if(w=='G' && !reader.source){reader.display(h,true);arrange(h);}
            reader.jump=w=='G';
            SetFocus(GetDlgItem(h,FIND_TERM));send(h,FIND_TERM,EM_SETSEL,0,-1);
            set(h,STATUS,w=='G'?L"输入行号后选择「跳到行」":L"输入文字，回车查找下一处");
            return 0;
        }
        int command=0;
        if(w==VK_F5)command=RELOAD;
        if(w==VK_LEFT && msg==WM_SYSKEYDOWN)command=BACK_BUTTON;
        if(w==VK_RETURN)command=id==QUERY?SEARCH:id==FIND_TERM?(reader.jump?GO_LINE:FIND_NEXT):id==ITEMS?OPEN_ROW:0;
        if(command){PostMessageW(h,WM_COMMAND,command,0);return 0;}
    }
    auto result=id==LOCAL_SUMMARY || id==LOCAL_BODY?
        draftEdits[id==LOCAL_BODY].dispatch(h,item,id,msg,w,l):DefSubclassProc(item,msg,w,l);
    if(id==LOCAL_SUMMARY || id==LOCAL_BODY)spelling.after(h,item,id,msg,w);
    if((id==LOCAL_SUMMARY || id==LOCAL_BODY) && ((msg==WM_CHAR && (w>=32 || w==VK_BACK)) ||
       msg==WM_PASTE || msg==WM_IME_ENDCOMPOSITION || (msg==WM_KEYDOWN && w==VK_DELETE)))
        completion.update(h,id);
    if(localMode && (id==ITEMS || id==LOG_FILES) &&
       (msg==WM_SETFOCUS || msg==WM_KILLFOCUS))InvalidateRect(item,nullptr,FALSE);
    if(id==LOCAL_BODY && (msg==WM_SIZE || msg==WM_SETTEXT || msg==WM_SETFONT))
        updateBodyScroll(h,id);
    if(id==PATCH_VIEW && msg==LB_SETCURSEL)patchView.updateReview(h);
    if(id==PATCH_VIEW && msg==WM_SIZE && !patchView.lines.empty())patchView.extent(h);
    if(id==PATCH_VIEW && (msg==WM_HSCROLL || msg==WM_MOUSEHWHEEL))InvalidateRect(item,nullptr,FALSE);
    if(id==ITEMS && localMode && localLog && (msg==WM_MOUSEWHEEL || msg==WM_VSCROLL || msg==WM_KEYDOWN))
        desktop.loadOlder(h,false);
    if(id==LOCAL_BODY && (msg==WM_PAINT || msg==WM_PRINTCLIENT) && !GetWindowTextLengthW(item) && GetFocus()!=item) {
        auto dc=msg==WM_PAINT?GetDC(item):(HDC)w;
        RECT rect{};GetClientRect(item,&rect);
        rect.bottom=px(h,17);
        label(dc,rect,L"说明（可选）",uiFonts(h).compactFont,muted);
        if(msg==WM_PAINT)ReleaseDC(item,dc);
    }
    if(id==LOCAL_BODY && (msg==WM_SETFOCUS || msg==WM_KILLFOCUS))InvalidateRect(item,nullptr,TRUE);
    if(id==DETAIL && reader.active && reader.source &&
       (msg==WM_PAINT || msg==WM_VSCROLL || msg==WM_MOUSEWHEEL || msg==WM_KEYDOWN || msg==EM_SCROLLCARET))
        InvalidateRect(GetDlgItem(h,GUTTER),nullptr,FALSE);
    return result;
}
BOOL CALLBACK installKeys(HWND item,LPARAM) {
    // The menu is a child of the workspace. Adjacent controls repainted
    // during hover or timer updates must respect its position in the Z order.
    auto style=GetWindowLongPtrW(item,GWL_STYLE);
    SetWindowLongPtrW(item,GWL_STYLE,style|WS_CLIPSIBLINGS);
    SetWindowSubclass(item,keyProc,1,0);
    scrollbars::attach(item);return TRUE;
}
bool overDivider(HWND h,const RECT& area=divider) {
    POINT pt{};GetCursorPos(&pt);ScreenToClient(h,&pt);
    return PtInRect(&area,pt);
}

INT_PTR CALLBACK mainProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_MOUSEMOVE || msg==WM_MOUSELEAVE || msg==WM_MOUSEHOVER) {
        commitButton.hover(h,h,msg,w,l);
        branchProgress.hover(h,msg,w,l);
    }
    if(commitButton.until && (msg==WM_SIZE || msg==WM_DPICHANGED || msg==WM_CANCELMODE || msg==WM_LBUTTONDOWN ||
       msg==WM_RBUTTONDOWN || msg==WM_COMMAND || (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE)))commitButton.close(h);
    cleanPull.outside(h,msg,w);
    filterPanel.outside(h,msg,w,l);
    diffPanel.outside(h,msg,w,l);
    if(whitespaceHint.open() && (msg==WM_SIZE || msg==WM_DPICHANGED || msg==WM_CANCELMODE ||
       msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE) ||
       whitespaceHint.stamp!=patchView.revision))whitespaceHint.close();
    syncPanel.outside(h,msg,w,l);
    if(completion.field && (msg==WM_SIZE || msg==WM_DPICHANGED || msg==WM_CANCELMODE || msg==WM_DROPFILES ||
       msg==WM_LBUTTONDOWN || (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE)))completion.close(h);
    if(titleBar.openMenu && (msg==WM_SIZE || msg==WM_DPICHANGED || msg==WM_CANCELMODE ||
       msg==WM_DROPFILES || (msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE)))menuPane.close(h);
    if(msg==WM_TIMER && w==1) {
        if(fullScreen.active)fullScreen.tick(h);
        if(workspaceZoom.until && GetTickCount64()>=workspaceZoom.until)workspaceZoom.hide(h);
    }
    if(msg==WM_COMMAND && LOWORD(w)>=VIEW_ZOOM_RESET && LOWORD(w)<=VIEW_ZOOM_OUT && HIWORD(w)==BN_CLICKED) {
        workspaceZoom.change(h,LOWORD(w));return TRUE;
    }
    if(msg==WM_KEYDOWN) {
        if(auto command=WorkspaceZoom::shortcut(w)){workspaceZoom.change(h,command);return TRUE;}
    }
    if(msg==WM_COMMAND && LOWORD(w)==VIEW_FULLSCREEN && HIWORD(w)==BN_CLICKED) {
        fullScreen.toggle(h);return TRUE;
    }
    if(msg==WM_KEYDOWN && FullScreen::shortcut(w)) {
        if(!(l&(1L<<30)))fullScreen.toggle(h);
        return TRUE;
    }
    if(fullScreen.active && msg==WM_SYSCOMMAND && !IsIconic(h)) {
        auto action=w&0xfff0;
        if(action==SC_MOVE || action==SC_SIZE || action==SC_MAXIMIZE)return TRUE;
        if(action==SC_RESTORE){fullScreen.toggle(h);return TRUE;}
    }
    if(msg==WM_DISPLAYCHANGE && fullScreen.active){fullScreen.refit(h);return TRUE;}
    if(msg==WM_SYSCOMMAND && (w&0xfff0)==SC_KEYMENU && titleBar.activate(h,l))return TRUE;
    if(msg==WM_COMMAND && titleBar.enabled && TitleBar::control(LOWORD(w)) && HIWORD(w)==BN_CLICKED) {
        titleBar.invoke(h,LOWORD(w));return TRUE;
    }
    if(cloning.job) {
        if(msg==WM_TIMER){cloning.poll(h);return TRUE;}
        if(msg==WM_CLOSE){cloning.stop(h,true);return TRUE;}
        if(msg==WM_COMMAND) {
            if(HIWORD(w)!=BN_CLICKED)return TRUE;
            int id=LOWORD(w);
            if(id==CLONE_CANCEL || id==IDCANCEL)cloning.stop(h,false);
            if(id==CLONE_RETRY && cloning.failed())cloning.launch(h);
            return TRUE;
        }
        if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONDBLCLK || msg==WM_CONTEXTMENU)return TRUE;
        if(msg==WM_DROPFILES){DragFinish(HDROP(w));return TRUE;}
        if(msg==WM_SETCURSOR)return FALSE;
    }
    switch(msg) {
    case WM_INITDIALOG: {
        SetWindowTextW(h,wide("MyGitHub v" MYGH_VERSION).c_str());
        BOOL useDark=dark;
        DwmSetWindowAttribute(h,20,&useDark,sizeof(useDark));
        workspaceZoom.window=h;
        workspaceZoom.requested=preferences.zoom;
        workspaceZoom.percent=workspaceZoom.fit(h);
        panes.load();fonts(h);externalTools.scan();
        localView.splitDiff=preferences.split;
        patchView.highlightCode=preferences.highlightCode;
        localView.filters=preferences.hideSpace;
        if(optionsUnavailable)MessageBoxW(h,L"无法读取本机选项。本次采用默认值，原文件会保留。",L"MyGitHub",MB_ICONWARNING);
        send(h,PIC_RANGE,TBM_SETRANGE,TRUE,MAKELPARAM(0,1000));
        send(h,PIC_RANGE,TBM_SETLINESIZE,0,10);
        send(h,PIC_RANGE,TBM_SETPAGESIZE,0,100);
        DragAcceptFiles(h,TRUE);
        send(h,LOCAL_SUMMARY,EM_SETCUEBANNER,TRUE,(LPARAM)L"提交摘要（必填）");
        send(h,LOCAL_BODY,EM_SETLIMITTEXT,65535);
        set(h,LOCAL_BODY,L"");
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索 GitHub 仓库");
        for(int id:{LOG_MESSAGE,LOG_SUBJECT})send(h,id,EM_EXLIMITTEXT,0,1024*1024);
        send(h,DETAIL,EM_EXLIMITTEXT,0,16*1024*1024);
        send(h,DETAIL,EM_SETBKGNDCOLOR,0,surface);
        send(h,CF_QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"筛选文件路径");
        send(h,DIFF_QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"在差异中查找");
        send(h,FIND_TERM,EM_SETCUEBANNER,TRUE,(LPARAM)L"输入文字或行号");
        EnumChildWindows(h,installKeys,0);
        for(int field:{LOCAL_SUMMARY,CF_QUERY,DIFF_QUERY,COMPARE_QUERY})
            SetWindowSubclass(GetDlgItem(h,field),darkCue,1,0);
        listTips.init(h);
        vault::Session initial;
#ifndef MYGH_SCREEN_FIXTURE
        try {loadPlaces();}catch(...){set(h,STATUS,L"无法加载本机仓库记录");}
        try { accounts=vault::load();initial=vault::initialSession(accounts,sessionFolder()); }
        catch(...){MessageBoxW(h,L"无法解锁账号记录，请检查本机凭据",L"MyGitHub",MB_ICONWARNING);}
#endif

        if(optionsUnavailable || !preferences.reopenRepository)initial.checkout=nullptr;
        selectAccount(h,initial.account,false,initial.checkout);
        desktop.resumeSession(h,initial);
        if(!vault::unavailable.empty())MessageBoxW(h,
            (std::to_wstring(vault::unavailable.size())+L" 个档案无法读取，其他账号仍可使用。请重新登录或恢复备份。原加密记录会保留。").c_str(),
            L"部分档案不可用",MB_ICONWARNING);
        titleBar.install(h);
        arrange(h);SetTimer(h,1,100,nullptr);
        return TRUE;
    }
    case WM_DROPFILES:dropRepositories(h,reinterpret_cast<HDROP>(w));return TRUE;
    case WM_ACTIVATEAPP:
        focusRefresh.activate(w!=0);return FALSE;
    case WM_ACTIVATE:
        if(LOWORD(w)==WA_INACTIVE){listTips.clear();historyDrag.cancel(h);}
        return FALSE;
    case WM_SETCURSOR:
        if((HWND)w==h && (overDivider(h) || overDivider(h,fileDivider) ||
           overDivider(h,panes.treeGrip) || overDivider(h,panes.branchGrip) || overDivider(h,panes.syncGrip))){SetCursor(LoadCursorW(nullptr,IDC_SIZEWE));return TRUE;}
        return FALSE;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if(localMode && localLog && IsWindowEnabled(GetDlgItem(h,COMPARE_QUERY)) &&
           compareSearch.inField(h,l)) {
            focusCompareSearch(h);return TRUE;
        }
        if(localMode)for(int id:{LOCAL_SUMMARY,LOCAL_BODY,CF_QUERY,DIFF_QUERY}) {
            auto field=GetDlgItem(h,id);
            if(!IsWindowVisible(field) || !IsWindowEnabled(field))continue;
            auto rect=inputBounds(h,field);
            if(PtInRect(&rect,POINT{short(LOWORD(l)),short(HIWORD(l))})){SetFocus(field);return TRUE;}
        }
        return dividerDrag.begin(h,l,msg==WM_LBUTTONDBLCLK);
    case WM_MOUSEMOVE:
        if(dividerDrag.active){dividerDrag.move(h,short(LOWORD(l)));return TRUE;}
        return FALSE;
    case WM_CONTEXTMENU:
        if(localMode && localView.syncMenu && (HWND(w)==GetDlgItem(h,RELOAD) || HWND(w)==GetDlgItem(h,SYNC_MORE))) {
            syncPanel.toggle(h);return TRUE;
        }
        if(localMode && HWND(w)==GetDlgItem(h,REPOSITORY)){showCurrentRepositoryMenu(h,l);return TRUE;}
        if(localMode && HWND(w)==GetDlgItem(h,BRANCH_PICK)){showCurrentBranchMenu(h,l);return TRUE;}
        if(HWND(w)==GetDlgItem(h,DIFF_COPY)){headerAction(h,true,l);return TRUE;}
        if(fileList(GetDlgCtrlID(HWND(w)))){showFileMenu(h,GetDlgCtrlID(HWND(w)),l);return TRUE;}
        if(localMode && localLog && HWND(w)==GetDlgItem(h,ITEMS)){showCommitMenu(h,l,false);return TRUE;}
        return FALSE;
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED:dividerDrag.finish(h,false);return FALSE;
    case WM_LBUTTONUP:
        if(dividerDrag.active){dividerDrag.finish(h,true);return TRUE;}
        return FALSE;
    case WM_GETMINMAXINFO: {
        if(fullScreen.active)return FALSE;
        auto mm=(MINMAXINFO*)l;
        mm->ptMinTrackSize={MulDiv(820,GetDpiForWindow(h),96),MulDiv(530,GetDpiForWindow(h),96)};
        return TRUE;
    }
    case WM_SIZE:
        historyDrag.cancel(h);
        if(GetDlgItem(h,DETAIL) && w!=SIZE_MINIMIZED){workspaceZoom.resize(h);arrange(h);}
        return TRUE;
    case WM_DPICHANGED: {
        historyDrag.cancel(h);
        auto pos=reinterpret_cast<RECT*>(l);
        fonts(h);patchView.measure(h);patchView.extent(h);
        compareSearch.resizeRows(h);
        if(fullScreen.active)fullScreen.refit(h);
        else SetWindowPos(h,nullptr,pos->left,pos->top,pos->right-pos->left,pos->bottom-pos->top,SWP_NOZORDER|SWP_NOACTIVATE);
        arrange(h);return TRUE;
    }
    case WM_ERASEBKGND:paintFrame(h,(HDC)w);return TRUE;
    case WM_PRINTCLIENT:paintFrame(h,(HDC)w);return TRUE;
    case WM_CTLCOLORDLG:return (INT_PTR)paper;
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC dc=(HDC)w;int id=GetDlgCtrlID((HWND)l);
        const bool field=id!=LOG_MESSAGE && (id!=STATUS || welcome());
        SetTextColor(dc,id==STATUS || id==STASH_HINT?muted:ink);
        SetBkColor(dc,field?surface:canvas);
        return (INT_PTR)(field?paper:rail);
    }
    case WM_MEASUREITEM: {
        auto measure=(MEASUREITEMSTRUCT*)l;
        measure->itemHeight=measure->CtlID==ACCOUNTS?MulDiv(23,GetDpiForWindow(h),96):42;
        return TRUE;
    }
    case WM_HSCROLL:
        if((HWND)l==GetDlgItem(h,PIC_RANGE) && imageReview.sliding()) {
            imageReview.position=int(send(h,PIC_RANGE,TBM_GETPOS));
            InvalidateRect(GetDlgItem(h,PIC_VIEW),nullptr,FALSE);return TRUE;
        }
        break;
    case WM_DRAWITEM: {
        if(w==DIFF_COPY)diffHeader.draw(h,*(DRAWITEMSTRUCT*)l);
        else if(w==EMPTY_PR_CHOICES)cleanPull.draw(h,*(DRAWITEMSTRUCT*)l);
        else if(w==COMMIT_HELP)commitButton.drawHelp(h,*(DRAWITEMSTRUCT*)l);
        else if(w==HINT_LIST || w==HINT_TITLE)completion.draw(h,*(DRAWITEMSTRUCT*)l);
        else if(w==DROP_BRANCHES)historyDrag.drawPanel(h,*(DRAWITEMSTRUCT*)l);
        else if(w==PICKER_LIST)compareSearch.draw(h,*(DRAWITEMSTRUCT*)l);
        else if(w==BINARY_VIEW)imageReview.binary.draw(h,*(DRAWITEMSTRUCT*)l);
        else if(w==MODULE_VIEW)imageReview.module.draw(h,*(DRAWITEMSTRUCT*)l);
        else if(w==MENU_PANE)menuPane.draw(h,*(DRAWITEMSTRUCT*)l);
        else drawControl(h,*(DRAWITEMSTRUCT*)l);
        return TRUE;
    }
    case WM_TIMER:
        desktop.poll(h);
        historyNotice.tick(h,GetTickCount64());
        commitButton.tick(h);
        patchView.transition.tick(h);
        fetching.poll(h);
        syncPanel.tick(h);
        branchPulls.expire(h);
        compareSearch.poll(h);
        completion.poll(h);
        spelling.poll(h);
        focusRefresh.poll(h);
        automaticFetch.poll(h);
        if(transfer.task.valid() && transfer.task.wait_for(0s)==std::future_status::ready) {
            auto result=transfer.task.get();
            if(selected>=0 && transfer.id==accounts.at(selected).value("id",""))
                set(h,STATUS,result.value("ok",false)?(result.value("verified",false)?L"已保存 · SHA-256 校验通过":L"已保存 · 仅校验了文件大小"):wide(result.value("error","")));
        }
        for(size_t index=0;index<jobs.size();) {
            if(jobs[index].future.wait_for(0s)!=std::future_status::ready){++index;continue;}
            auto job=std::move(jobs[index]);
            jobs.erase(jobs.begin()+index); // show() can enqueue a README request.
            if(job.version!=generation)continue;
            auto response=job.future.get();
            if(job.preview) {
                if(waitingForReadme && response.value("ok",false)) {
                    reader.open(h,response);
                    reader.active=false;
                }
                waitingForReadme=false;
            } else {show(h,response);arrange(h);}
        }
        return TRUE;
    case WM_SETTINGCHANGE:case WM_THEMECHANGED:
        scrollbars::settingsChanged();
        [[fallthrough]];
    case WM_ENABLE:
        if(IsWindowEnabled(h) && preferences.theme==prefs::systemDefault && GetDlgItem(h,DETAIL))
            updateTheme(h,nullptr,preferences.theme,preferences.style);
        return FALSE;
    case WM_COMMAND: {
        int id=LOWORD(w);
        if(branchProgress.visible() && (id==BRANCH_PICK || id==BRANCH_BADGE || id==REPOSITORY ||
           id==WORKTREE_PICK || id==RETURN_BRANCH || id==NEW_BRANCH))return TRUE;
        if(id==FILE_COPY_FULL && HWND(l)==GetDlgItem(h,DIFF_COPY)) {
            headerAction(h,false,-1,true);return TRUE;
        }
        if(id==DIFF_COPY) {
            if(HIWORD(w)==BN_CLICKED)headerAction(h,false,-1);
            return TRUE;
        }
        if(id==EMPTY_PR_CHOICES)return TRUE;
        if(id==EMPTY_PR_MORE) {
            if(HIWORD(w)==BN_CLICKED)cleanPull.toggle(h);
            return TRUE;
        }
        if((HistoryNotice::button(id) || id==UNDO_PICK) && HIWORD(w)==BN_CLICKED){historyNotice.invoke(h,id);return TRUE;}
        if(FetchNotice::button(id) && HIWORD(w)==BN_CLICKED){fetchNotice.invoke(h,id);return TRUE;}
        if(id==SYNC_MORE && HIWORD(w)==BN_CLICKED) {
            if(fetching.visible())fetching.stop(h);else syncPanel.toggle(h);
            return TRUE;
        }
        if((id==LOCAL_BODY || id==LOCAL_SUMMARY) && HIWORD(w)==EN_CHANGE)spelling.changed(h);
        if(id==LOCAL_BODY && HIWORD(w)==EN_CHANGE)updateBodyScroll(h);
        if(id==LOG_RECENT) {
            if(HIWORD(w)==BN_CLICKED && recentCommit.current())desktop.command(h,id,0);
            return TRUE;
        }
        if(localMode && (id==CREDIT_EDIT || id==COMMIT_OPTIONS || id==SUMMARY_HINT))return desktop.command(h,id,HIWORD(w));
        if(id==MERGE_OVERVIEW || id==MERGE_ABORT){showMergeOverview(h,id);return TRUE;}
        if(id==CONFLICT_REVIEW) {
            if(HIWORD(w)==BN_CLICKED && noticeBar()==NoticeBar::conflict &&
               IsWindowVisible(GetDlgItem(h,id)) && IsWindowEnabled(GetDlgItem(h,id))) {
                if(listTips.list==GetDlgItem(h,CONFLICT_NOTICE))listTips.clear();
                showMergeOverview(h,MERGE_OVERVIEW);
            }
            return TRUE;
        }
        if(id==TAG_PENDING) {
            if(desktop.canPublishPending())desktop.tagAction(h,TAG_PENDING,Json::object());
            return TRUE;
        }
        if(id==LOG_JUMP){jumpToCommit(h);return TRUE;}
        if(id==FILE_JUMP) {
            if(fileList(LOG_FILES) && !desktop.busy()) {
                if(localView.readingCommit() && !localView.files.empty())SendMessageW(h,WM_COMMAND,LOG_EXPAND,0);
                jumpToFile(h,localView.files);
            }
            return TRUE;
        }
        if(id==SHORTCUT_GUIDE) {
            if(titleBar.openMenu)menuPane.close(h);
            if(TitleBar::menuFocused(h))titleBar.exitMenu(h);
            auto focus=GetFocus();
            bool editing=focus && GetParent(focus)==h && workspaceInput(GetDlgCtrlID(focus));
            DWORD anchor=0,caret=0;
            if(editing)SendMessageW(focus,EM_GETSEL,WPARAM(&anchor),LPARAM(&caret));
            ShortcutGuide guide;
            DialogBoxParamW(app,MAKEINTRESOURCEW(SHORTCUT_GUIDE),h,ShortcutGuide::proc,LPARAM(&guide));
            if(focus && IsChild(h,focus) && IsWindowVisible(focus) && IsWindowEnabled(focus)) {
                SetFocus(focus);
                if(editing)SendMessageW(focus,EM_SETSEL,anchor,caret);
            }
            return TRUE;
        }
        if(id==FILE_SELECT_ALL){selectVisibleChanges(h);return TRUE;}
        if(id==DISCARD_SELECTED || id==DISCARD_ALL || id==DISCARD_RESTORE){discardCommand(h,id);return TRUE;}
        if(id>=CF_TOGGLE_BAR && id<=CF_RELAX){desktop.filterCommand(h,id,HIWORD(w));return TRUE;}
        if(localMode && (id==BINARY_COPY || id==BINARY_REVEAL)) {
            if(!desktop.task.valid())imageReview.binary.command(h,id,STATUS);
            return TRUE;
        }
        if(localMode && id>=MODULE_BEFORE && id<=MODULE_WEB) {
            const auto& preview=imageReview.module;
            if(!desktop.task.valid() && preview.ready() && IsWindowVisible(GetDlgItem(h,id))) {
                if(id==MODULE_OPEN && preview.data.contains("target") && !localView.merging())
                    desktop.switchTree(h,preview.data.at("target"));
                else preview.command(h,id,STATUS);
            }
            return TRUE;
        }
        if(localMode && id>=PIC_TWO && id<=PIC_DIFF && imageReview.pair.paired()) {
            if(GetCapture()==GetDlgItem(h,PIC_VIEW))ReleaseCapture();
            imageReview.mode=id;
            imageReview.bounds={};
            arrange(h);
            for(int i=PIC_VIEW;i<=PIC_DIFF;++i)InvalidateRect(GetDlgItem(h,i),nullptr,FALSE);
            return TRUE;
        }
        if(localMode && id==DIFF_REVEAL && localView.ignoreWhitespace()){diffCommand(h,DIFF_SPACE,0);return TRUE;}
        if(localMode && ((id>=DIFF_OPTIONS && id<=DIFF_CLOSE) || id==DIFF_CLEAR || id==DIFF_CONTEXT || id==DIFF_SYNTAX || (id>=DIFF_REVIEW && id<=REVIEW_CLOSE))){diffCommand(h,id,HIWORD(w));return TRUE;}
        if(id==IDCANCEL){EndDialog(h,0);return TRUE;}
        if(desktop.busy() && !localMode && (id==QUICK_LOGIN || id==NEW_ACCOUNT || id==IMPORT_ZIP || id==DAV_SYNC || id==ACCOUNT_CENTER))return TRUE;
        if(localView.externalSequence() && (id==BRANCH_PICK || id==RETURN_BRANCH || id==NEW_BRANCH)) {
            if(localView.canContinue())showMergeOverview(h,MERGE_OVERVIEW);
            else set(h,STATUS,wide(localView.mergeState.value("blocked","请在原工具中继续操作")));
            return TRUE;
        }
        if(localMode && localView.detached && id==RETURN_BRANCH) {
            desktop.returnToBranch(h);return TRUE;
        }
        if(localMode && id==LOCAL_COMMIT && !localLog && !IsWindowEnabled(GetDlgItem(h,LOCAL_COMMIT))) {
            commitButton.show(h,false);return TRUE;
        }
        if(localMode && localView.detached && !localView.merging() && id==LOCAL_COMMIT && !localLog) {
            if(!desktop.task.valid())createBranch(h);
            return TRUE;
        }
        if(localMode && localView.detached && (id==BRANCH_RENAME || id==BRANCH_DELETE || id==BRANCH_MERGE || id==BRANCH_UPDATE ||
           id==BRANCH_SQUASH || id==BRANCH_REBASE || id==UNDO_REBASE || id==STASH_SAVE || id==GIT_PULL || id==GIT_PUSH)) {
            set(h,STATUS,L"正在查看历史版本，请先切换或新建分支");return TRUE;
        }
        if(localMode && ((id>=STASH_SAVE && id<=STASH_NEXT) || id==STASH_CHOOSE)){desktop.stashCommand(h,id);return TRUE;}
        if(id==COMPARE_QUERY) {
            if(HIWORD(w)==EN_SETFOCUS)compareSearch.begin(h);
            if(HIWORD(w)==EN_CHANGE)compareSearch.filter(h);
            return TRUE;
        }
        if(localMode && localLog && id==COMPARE_END && localView.choosing) {
            compareSearch.clear(h);return TRUE;
        }
        if(localMode && localLog && ((id>=COMPARE_END && id<=COMPARE_SQUASH) || id==COMPARE_REBASE)) {
            desktop.compareAction(h,id);return TRUE;
        }
        if(localMode && localLog && (id==LOG_INCLUDED || id==LOG_EXCLUDED)){showRangeDetails(h,id==LOG_EXCLUDED);return TRUE;}
        if(localMode && localLog && id==LOG_PEOPLE){showContributors(h,desktop.cursor);return TRUE;}
        if(localMode && localLog && id==LOG_FILL){desktop.fillCommitRange(h);return TRUE;}
        if(localMode && localLog && id==LOG_MORE){desktop.loadOlder(h,true);return TRUE;}
        if(localMode && localLog && id==LOG_EXPAND) {
            if(rows.empty())return TRUE;
            localView.expanded=!localView.expanded;
            arrange(h);
            if(!localView.commits.multiple()) {
                auto focus=GetDlgItem(h,localView.expanded?LOG_MESSAGE:ITEMS);
                if(IsWindowVisible(focus) && IsWindowEnabled(focus))SetFocus(focus);
            }
            return TRUE;
        }
        if(localMode && historyCommand(id)) {
            if(id==LOG_ACTIONS)showCommitMenu(h,0,true);
            else desktop.historyAction(h,id);
            return TRUE;
        }
        if(localMode && id==EMPTY_ACTION) {
            if(HIWORD(w)==BN_CLICKED && !desktop.task.valid() && rows.empty() && !localLog && !localView.stash &&
               !localView.suggestions.empty() && localView.suggestions.front().button==id &&
               (localView.suggestions.front().compareUrl.empty() || cleanPull.available(h)))
                SendMessageW(h,WM_COMMAND,localView.suggestions.front().command,0);
            return TRUE;
        }
        if(localMode && id==EMPTY_WEB) {
            if(!desktop.busy() && desktop.origin.contains("repo"))
                browser(h,"https://github.com/"+desktop.contributionRepo());
            return TRUE;
        }
        if(id==BRANCH_BADGE) {
            if(HIWORD(w)==BN_CLICKED && branchBadgeReady(h))
                SendMessageW(h,WM_COMMAND,branchPulls.canInspect()?BRANCH_CHECKS:BRANCH_PULLS,0);
            return TRUE;
        }
        if(localMode && id==BRANCH_CHECKS){showBranchChecks(h);return TRUE;}
        if(localMode && (id==BRANCH_WEB || id==BRANCH_COMPARE_WEB || id==BRANCH_PULLS || id==BRANCH_PULL_WEB)) {
            BranchTarget target{desktop.version.value("branch","")};
            if(desktop.busy())set(h,STATUS,L"请等待仓库操作完成后重试");
            else if(localView.detached || !target.allows(id))set(h,STATUS,id==BRANCH_COMPARE_WEB?
                L"请先切换到已发布的分支，并抓取 origin 更新跟踪记录":L"请先核对 origin 上游分支及拉取请求");
            else target.run(h,id);
            return TRUE;
        }
        if(localMode && id==SYNC_PREVIEW) {
            if(!desktop.task.valid())previewSync(h);
            else if(desktop.operation=="diff")desktop.deferred=id;
            return TRUE;
        }
        if(localMode && id==PR_PREVIEW) {
            if(!desktop.task.valid())previewPull(h);
            else if(desktop.operation=="diff")desktop.deferred=id;
            return TRUE;
        }
        if(localMode && id==PULL_COMPARE) {
            auto url=pullCompareUrl();
            if(desktop.busy())set(h,STATUS,L"请等待仓库操作完成后重试");
            else if(url.empty())set(h,STATUS,desktop.forkParent().is_object()?L"请先确认当前分支已与 origin 同步":
                L"请先切换到非默认分支，并确认已与 origin 同步");
            else browser(h,url);
            return TRUE;
        }
        if(localMode && (id==BRANCH_RENAME || id==BRANCH_DELETE)) {
            if(desktop.task.valid()){if(desktop.operation=="diff")desktop.deferred=id;}
            else if(id==BRANCH_RENAME)createBranch(h,true);
            else chooseBranchToDelete(h);
            return TRUE;
        }
        if(localMode && id==RELOAD && l && HIWORD(w)==BN_CLICKED) {
            if(fetching.visible())return TRUE;
            id=desktop.syncAction();
        }
        if(fetching.job && ((id>=GIT_CLONE && id<=GIT_PUSH) || id==PUBLISH_REPO)) {
            set(h,STATUS,L"请等待抓取结束，或先取消抓取");return TRUE;
        }
        if(localView.merging() && (id==BRANCH_UPDATE || id==BRANCH_MERGE || id==BRANCH_REBASE || id==BRANCH_SQUASH || id==MERGE_ORIGIN)) {
            showMergeOverview(h,MERGE_OVERVIEW);return TRUE;
        }
        if(localMode && (id==REBASE_RESUME || id==REBASE_FORGET)){desktop.draftCommand(h,id);return TRUE;}
        if(localMode && id==BRANCH_UPDATE) {
            if(desktop.operation=="diff" && desktop.task.valid())desktop.deferred=id;
            else updateFromDefault(h);
            return TRUE;
        }
        if(localMode && id==UNDO_REBASE){desktop.undoRebase(h);return TRUE;}
        if(localMode && (id==BRANCH_MERGE || id==BRANCH_SQUASH || id==BRANCH_REBASE || id==MERGE_ORIGIN)){
            if(desktop.operation=="diff" && desktop.task.valid())desktop.deferred=id;
            else chooseMerge(h,id);
            return TRUE;
        }
        if(localMode && (id==PUBLISH_REPO || (id==GIT_PUSH && desktop.syncAction()==PUBLISH_REPO))) {
            if(desktop.operation=="diff" && desktop.task.valid())desktop.deferred=PUBLISH_REPO;
            else if(!desktop.task.valid())publishRepository(h);
            return TRUE;
        }
        if(id>=GIT_CLONE && id<=GIT_PUSH) {
            if(desktop.operation=="diff" && desktop.task.valid())desktop.deferred=id;
            else desktop.sync(h,id);
            return TRUE;
        }
        if(localMode && desktop.task.valid() && desktop.operation=="diff" &&
            (id==REPOSITORY || id==BRANCH_PICK || id==WORKTREE_PICK || id==TREE_NEW || id==TREE_RESTORE || id==LOG_COMPARE || id==LOCAL_OPEN || id==ACCOUNTS || (id>=MENU_FILE && id<=MENU_HELP))) {
            desktop.deferred=id;return TRUE;
        }
        if(localMode && (repositoryAction(id) || id==LIB_CLEAR || id==TOOL_ONCE || id==LOCAL_INFO)) {
            if(id==LOCAL_INFO)id=LIB_REVEAL;
            if(!desktop.task.valid())repositoryCommand(h,id,desktop.path);
            else if(desktop.operation=="diff")desktop.deferred=id;
            return TRUE;
        }
        if(localMode && id==TREE_NEW){newWorktree(h);return TRUE;}
        if(localMode && id==TREE_RESTORE){archiveTree(h,nullptr);return TRUE;}
        if(localMode && id==WORKTREE_PICK) {
            if(!desktop.task.valid())pickLocal(h,id);
            return TRUE;
        }
        if(id==RECENT_LOCAL && !desktop.task.valid()){pickLocal(h,id);return TRUE;}
        if(localMode && id==REPO_ACCOUNT) {
            if(!desktop.task.valid())switchRepositoryAccount(h);
            else if(desktop.operation=="diff")desktop.deferred=id;
            return TRUE;
        }
        if(localMode && id==REPOSITORY_SETTINGS) {
            if(!desktop.task.valid())openRepositorySettings(h);
            else if(desktop.operation=="diff")desktop.deferred=id;
            return TRUE;
        }
        int editIndex=selected;
        if(id==APP_OPTIONS || id==APP_APPEARANCE || id==TOOL_SETTINGS || (id==COMMIT_IDENTITY && localMode && !localLog)) {
            if(desktop.task.valid()) {
                if(desktop.operation=="diff")desktop.deferred=id;
                return TRUE;
            }
            if(id==COMMIT_IDENTITY) {
                CommitIdentity identity{wide(desktop.author),wide(desktop.email),gitSettings().custom(),!localView.amendSha.empty()};
                auto action=DialogBoxParamW(app,MAKEINTRESOURCEW(COMMIT_ID_DIALOG),h,identityProc,(LPARAM)&identity);
                if(action==REPO_ACCOUNT){switchRepositoryAccount(h);return TRUE;}
                if(action==REPOSITORY_SETTINGS){openRepositorySettings(h,RepositorySettings::Identity);return TRUE;}
                if(action!=COMMIT_GIT_OPTIONS)return TRUE;
            }
            id=openPreferences(h,editIndex,id==APP_APPEARANCE?2:id==TOOL_SETTINGS?4:id==COMMIT_IDENTITY?1:0);
            if(id==OPT_SWITCH){remember(h);selectAccount(h,editIndex);return TRUE;}
            if(id!=EDIT_ACCOUNT && id!=NEW_ACCOUNT && id!=QUICK_LOGIN && id!=ROUTE_CENTER)return TRUE;
        }
        if(id==CREATE_REPO) {
            if(!desktop.task.valid())createRepository(h);
            else if(desktop.operation=="diff")desktop.deferred=id;
            return TRUE;
        }
        if(id==LOCAL_OPEN){if(!desktop.task.valid())desktop.open(h);return TRUE;}
        if(localMode && id>=MENU_FILE && id<=MENU_HELP){mainMenu(h,id,l?0:HIWORD(w)?-1:1);return TRUE;}
        if(localMode && id==LOG_COMPARE){focusCompareSearch(h);return TRUE;}
        if(localMode && id==DIFF_NOTICE && HIWORD(w)==BN_CLICKED) {
            patchView.nextDirection(h,GetKeyState(VK_SHIFT)<0);return TRUE;
        }
        if(localMode && id==DIFF_CHECKOUT) {
            if(!desktop.task.valid() && hasCheckoutNotice() && IsWindowVisible(GetDlgItem(h,DIFF_CHECKOUT))) {
                auto detail=patchView.checkout;
                DialogBoxParamW(app,MAKEINTRESOURCEW(EOL_DIALOG),h,CheckoutNotice::window,LPARAM(&detail));
            }
            return TRUE;
        }
        if(id==ACCOUNTS || id==REPOSITORY || id==BRANCH_PICK){toolbarMenu(h,id);return TRUE;}
        if(localMode && (id==LFS_CHECKOUT || id==PATCH_VIEW || id==LOCAL_HUNK || id==ITEMS || id==PICK_ALL || id==LOCAL_TOGGLE || id==LOG_FILES || id==LOG_COPY || id==RELOAD || id==BACK_BUTTON || id==OPEN_ROW ||
                (id>=LOCAL_CHANGES && id<=LOCAL_BODY)))return desktop.command(h,id,HIWORD(w));
        if(id==WORKBENCH && selected>=0){remember(h);home(h,WORKBENCH,{{"op","home"}});return TRUE;}
        if(id>=REPO_TAB && id<REPO_TAB+7 && overviewIndex()>=0) {
            remember(h);
            history.resize(overviewIndex()+1);
            if(id!=REPO_TAB) {
                Json q={{"op",sections[id-REPO_TAB]},{"repo",history.back().at("repo")},{"ref",history.back().value("ref","")}};
                history.push_back(std::move(q));
            }
            refresh(h);return TRUE;
        }
        if(reader.active) {
            if(id==GO_LINE || id==FIND_NEXT){reader.locate(h,id==GO_LINE);reader.jump=false;return TRUE;}
            if(id==EDIT_BLOB && reader.edit.is_object()) {
                Editor editor;editor.data=reader.edit;
                if(DialogBoxParamW(app,MAKEINTRESOURCEW(COMPOSE),h,composeProc,(LPARAM)&editor)==IDOK)refresh(h);
                return TRUE;
            }
            if(id==COPY_TEXT){reader.copy(h);return TRUE;}
            if(id==SOURCE_MODE){reader.display(h,!reader.source);arrange(h);return TRUE;}
        }
        if(id==IMPORT_ZIP && welcome() && l) {
            HMENU menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING,IMPORT_ZIP,L"从本机 ZIP 恢复…");
            AppendMenuW(menu,MF_STRING,DAV_SYNC,L"WebDAV 同步…");
            id=popup(h,IMPORT_ZIP,menu);
            if(!id)return TRUE;
        }
        if(id==DAV_SYNC) {
            DavDialog state;
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(DAV_DIALOG),h,davProc,(LPARAM)&state)!=IDOK)return TRUE;
            Editor e;e.restoring=true;e.data=std::move(state.chosen);
            for(int i=0;i<int(accounts.size());++i)if(accounts[i].at("id")==e.data.at("id"))e.index=i;
            if(e.index>=0 && MessageBoxW(h,L"核验并保存后将替换本机同一账号的登录信息和代理。继续？",
                L"更新本机档案",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return TRUE;
            remember(h);
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(ACCOUNT),h,editProc,(LPARAM)&e)==IDOK) {
                if(e.index<0){e.index=int(accounts.size());accounts.push_back(e.data);}
                else accounts[e.index]=e.data;
                selectAccount(h,e.index);
            }
            return TRUE;
        }
        if(id==IMPORT_ZIP) {
            remember(h);
            wchar_t file[MAX_PATH]{};
            OPENFILENAMEW dialog{sizeof dialog};
            dialog.hwndOwner=h;dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;
            dialog.lpstrFilter=L"ZIP (*.zip)\0*.zip\0";
            dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
            if(!GetOpenFileNameW(&dialog))return TRUE;
            Import state;
            std::ifstream input(std::filesystem::path(file),std::ios::binary|std::ios::ate);
            auto n=static_cast<std::streamoff>(input.tellg());
            if(n<=0 || n>64*1024*1024){set(h,STATUS,L"备份不可读或超过 64 MiB");return TRUE;}
            state.bytes.resize(static_cast<size_t>(n));
            if(!input.seekg(0).read(state.bytes.data(),n)){set(h,STATUS,L"读取备份失败");return TRUE;}
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(RESTORE_DIALOG),h,restoreProc,(LPARAM)&state)==IDOK) {
                Editor e;e.restoring=true;e.data=std::move(state.selectedProfile);
                if(DialogBoxParamW(app,MAKEINTRESOURCEW(ACCOUNT),h,editProc,(LPARAM)&e)==IDOK) {
                    accounts.push_back(e.data);selectAccount(h,static_cast<int>(accounts.size())-1);
                }
            }
            return TRUE;
        }
        if(id==EXPORT_ZIP && !accounts.empty()){
            BackupKey key;
            if(DialogBoxParamW(app,MAKEINTRESOURCEW(ZIP_DIALOG),h,zipProc,(LPARAM)&key)==IDOK)set(h,STATUS,L"已保存加密 ZIP，请妥善保管密码");
            return TRUE;
        }
        if(id==AUTHORIZE && selected>=0) {
            Directory chooser;
            DialogBoxParamW(app,MAKEINTRESOURCEW(AUTHORIZE_DIALOG),h,authorizeProc,(LPARAM)&chooser);
            return TRUE;
        }
        if(id==ROUTE_CENTER){openRoutes(h,false);return TRUE;}
        if(id==ACCOUNT_CENTER) {
            Directory d;
            auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(DIRECTORY_DIALOG),h,directoryProc,(LPARAM)&d);
            if(result==IDOK && d.choice>=0){remember(h);selectAccount(h,d.choice);return TRUE;}
            if(result==QUICK_LOGIN)id=QUICK_LOGIN;
            else if(result==EDIT_ACCOUNT && d.choice>=0){id=EDIT_ACCOUNT;editIndex=d.choice;}
            else return TRUE;
        }
        if(id==NEW_ACCOUNT || id==EDIT_ACCOUNT || id==QUICK_LOGIN){
            remember(h);
            Editor e;
            e.quick=id==QUICK_LOGIN;
            e.index=id==EDIT_ACCOUNT?editIndex:-1;
            e.data=e.index<0?Json::object():accounts.at(e.index);
            auto result=editAccount(h,e);
            if(result==IDOK){
                if(e.index<0){e.index=static_cast<int>(accounts.size());accounts.push_back(e.data);}
                else accounts[e.index]=e.data;
                selectAccount(h,id==EDIT_ACCOUNT && selected>=0?selected:e.index);
            } else if(result==DELETE_ACCOUNT) {
                workspaces.erase(accounts.at(e.index).at("id").get<std::string>());
                accounts.erase(accounts.begin()+e.index);
                selectAccount(h,accounts.empty() || selected==e.index?-1:selected>e.index?selected-1:selected);
            }
        } else if(id>=NAV && id<NAV+5) {
            remember(h);
            if(selected>=0 && nav!=id) {
                auto& stack=workspaces[accounts.at(selected).at("id").get<std::string>()].screens[id];
                if(!stack.empty()) {
                    nav=id;history=stack;
                    for(int n=NAV;n<NAV+5;++n)InvalidateRect(GetDlgItem(h,n),nullptr,TRUE);
                    refresh(h);return TRUE;
                }
            }
            home(h,id,{{"op",ops[id-NAV]}});
        }
        else if(id==SEARCH && !text(h,QUERY).empty()){remember(h);home(h,SEARCH,{{"op","search"},{"query",readField(h,QUERY)}});}
        else if(id==RELOAD)refresh(h);
        else if(id==BACK_BUTTON && history.size()>1){history.pop_back();refresh(h);}
        else if(id==OPEN_ROW || (id==ITEMS && HIWORD(w)==LBN_DBLCLK))selectItem(h,true);
        else if(id==ITEMS && HIWORD(w)==LBN_SELCHANGE)selectItem(h,false);
        return TRUE;
    }}
    return FALSE;
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int) {
    app=instance;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    InitCommonControls();
    if(!LoadLibraryW(L"Msftedit.dll"))return 1;
    try {preferences=prefs::Settings::read(settingsFolder());}
    catch(...) {optionsUnavailable=true;}
    dark=themeIsDark(preferences.theme);
    applyPalette(preferences.style);
    ULONG_PTR graphics{};
    Gdiplus::GdiplusStartupInput options;
    if(Gdiplus::GdiplusStartup(&graphics,&options,nullptr)!=Gdiplus::Ok)return 1;
    auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    auto result=DialogBoxW(instance,MAKEINTRESOURCEW(MAIN),nullptr,mainProc);
    fetching.shutdown();
    if(cloning.job){cloning.job->progress.cancel=true;cloning.job.reset();}
    transfer.cancel=true;
    if(transfer.task.valid())transfer.task.wait();
    jobs.clear();
    if(repositoryReader.task.valid())repositoryReader.task.wait();
    if(desktop.task.valid())desktop.task.wait();
    if(desktop.older.valid())desktop.older.wait();
    if(focusRefresh.worker.valid())focusRefresh.worker.wait();
    if(compareSearch.worker.valid())compareSearch.worker.wait();
    if(spelling.worker.valid())spelling.worker.wait();
    if(SUCCEEDED(com))CoUninitialize();
    Gdiplus::GdiplusShutdown(graphics);
    workspaceFonts.release();dialogFonts.release();
    DeleteObject(rail);DeleteObject(paper);
    return result==-1?1:0;
}
