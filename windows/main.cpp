#include "vault.hpp"
#include "ui.h"
#include "backup.hpp"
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
#include <map>
#include <dwmapi.h>
#include <algorithm>
#include <chrono>
#include <string_view>
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {
using mygh::Json;
using namespace std::chrono_literals;
HINSTANCE app;
HFONT heading, mono;
HBRUSH rail, paper;
bool dark=false;
COLORREF canvas,surface,ink,accent,highlight,muted;
struct Workspace {
    int tab=NAV;
    std::map<int,std::vector<Json>> screens;
    std::map<std::string,std::pair<std::wstring,std::wstring>> drafts;
};
std::map<std::string,Workspace> workspaces;
int nav = NAV;
const char* ops[] = {"repos","stars","issues","pulls","inbox"};
const wchar_t* titles[] = {L"我的仓库",L"我的收藏",L"Issues",L"Pull Requests",L"未读消息"};
std::vector<Json> accounts, history;
Json rows = Json::array();
int selected = -1;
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
std::string readField(HWND h,int id) {
    auto w=text(h,id);
    int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,nullptr,0,nullptr,nullptr);
    std::string s(n,0);
    WideCharToMultiByte(CP_UTF8,0,w.c_str(),-1,s.data(),n,nullptr,nullptr);
    SecureZeroMemory(w.data(),w.size()*sizeof(wchar_t));
    if(!s.empty())s.pop_back();
    return s;
}
void set(HWND h,int id,const std::wstring& s){SetDlgItemTextW(h,id,s.c_str());}
void enabled(HWND h,int id,bool on){ EnableWindow(GetDlgItem(h,id),on); }
LRESULT send(HWND h,int id,UINT msg,WPARAM w=0,LPARAM l=0){return SendDlgItemMessageW(h,id,msg,w,l);}
#include "reader.inc"
#include "workbench.inc"
void arrange(HWND h);
void show(HWND h,const Json& r);
std::future<Json> request(Json p,Json q) {
    return std::async(std::launch::async,[p=std::move(p),q=std::move(q)]{return mygh::execute(p,q);});
}
bool browser(HWND h,const std::string& url) {
    if((INT_PTR)ShellExecuteW(h,L"open",wide(url).c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32)return true;
    set(h,INFO,L"无法打开默认浏览器");return false;
}
std::string display(const Json& p) { return (p.contains("sshRepo")?"":"@")+p.value("login",""); }

INT_PTR CALLBACK zipProc(HWND h,UINT msg,WPARAM w,LPARAM) {
    if(msg==WM_INITDIALOG) {
        for(int id:{PASS_INPUT,ZIP_AGAIN}) send(h,id,EM_SETLIMITTEXT,0);
        return TRUE;
    }
    if(msg!=WM_COMMAND) return FALSE;
    if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    if(LOWORD(w)!=IDOK) return FALSE;
    struct Secret {
        std::string value;
        ~Secret(){SecureZeroMemory(value.data(),value.size());}
    };
    try {
        Secret pw{readField(h,PASS_INPUT)},again{readField(h,ZIP_AGAIN)};
        if(pw.value.find_first_not_of(" \t")==std::string::npos) {
            set(h,INFO,L"请输入备份密码");return TRUE;
        }
        if(pw.value!=again.value) {
            set(h,INFO,L"两次输入的密码不一致");return TRUE;
        }
        auto bytes=mygh::makeBackup(accounts,pw.value);
        set(h,PASS_INPUT,L"");set(h,ZIP_AGAIN,L"");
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
        EndDialog(h,IDOK);
    } catch(...) {set(h,INFO,L"无法加密备份，请重试");}
    return TRUE;
}

void updateMode(HWND h,const Json& p) {
    bool ssh=IsDlgButtonChecked(h,SSH_MODE)==BST_CHECKED;
    for(int id:{SSH_HINT,SSH_REPO,SSH_KEY,SSH_CERT,SSH_CLEAR,SSH_PHRASE})
        ShowWindow(GetDlgItem(h,id),ssh?SW_SHOW:SW_HIDE);
    for(int id:{WEB_HINT,OAUTH_LOGIN,TOKEN_INPUT,DEVICE_LOGIN,WEB_SCOPE,NOTICE_SCOPE})ShowWindow(GetDlgItem(h,id),ssh?SW_HIDE:SW_SHOW);
    set(h,SSH_KEY,p.value("sshKey","").empty()?L"选择私钥":L"更换私钥");
    set(h,SSH_CERT,p.value("sshCert","").empty()?L"选择证书（可选）":L"更换证书");
    set(h,INFO,ssh?L"保存前会连接 GitHub 读取分支。更换仓库或密钥请新建档案。":L"保存前会验证账号身份。凭据由 Windows DPAPI 保护。");
    SendMessageW(h,DM_SETDEFID,ssh || p.contains("id")?IDOK:OAUTH_LOGIN,0);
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

INT_PTR CALLBACK authorizeProc(HWND h,UINT msg,WPARAM w,LPARAM) {
    if(msg==WM_INITDIALOG){
        for(size_t i=0;i<accounts.size();++i) {
            const auto& p=accounts.at(i);
            if(p.contains("sshRepo"))continue;
            auto pos=send(h,ACCOUNTS,CB_ADDSTRING,0,(LPARAM)wide(display(p)).c_str());
            send(h,ACCOUNTS,CB_SETITEMDATA,pos,i);
            if(i==selected)send(h,ACCOUNTS,CB_SETCURSEL,pos);
        }
        send(h,OAUTH_FIELD,EM_SETCUEBANNER,TRUE,(LPARAM)L"https://github.com/login/oauth/authorize?…");
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK) {
        auto index=send(h,ACCOUNTS,CB_GETITEMDATA,send(h,ACCOUNTS,CB_GETCURSEL));
        if(index<0 || (size_t)index>=accounts.size())return TRUE;
        auto login=accounts.at(index).value("login","");
        auto r=mygh::execute({{"login",login}},{{"op","authorize"},{"link",readField(h,OAUTH_FIELD)}});
        if(!r.value("ok",false))set(h,INFO,wide(r.value("error","")));
        else if(browser(h,r.value("url","")))EndDialog(h,IDOK);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    return FALSE;
}
struct DeviceFlow {
    Json route;
    std::string client, device, token, session, url;
    bool web=false,full=false,notices=false,automatic=false;
    ~DeviceFlow() { if(!session.empty())mygh::cancelBrowserLogin(session); }
    std::future<Json> task;
    ULONGLONG end=0,next=0;
    int delay=5;
};
INT_PTR CALLBACK deviceProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto state=reinterpret_cast<DeviceFlow*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG){
        SetWindowLongPtrW(h,DWLP_USER,l);
        auto& flow=*reinterpret_cast<DeviceFlow*>(l);
        if(flow.web) {
            auto start=mygh::execute(flow.route,{{"op","browserStart"},{"privateRepos",flow.full},{"notifications",flow.notices}});
            if(!start.value("ok",false)) {
                set(h,INFO,wide(start.value("error","")));enabled(h,IDOK,false);return TRUE;
            }
            flow.session=start.at("session").get<std::string>();
            flow.url=start.at("url").get<std::string>();
            set(h,INFO,wide("授权服务  "+mygh::exchangeOrigin()));
            browser(h,flow.url);
            SetTimer(h,5,450,nullptr);return TRUE;
        }
        CheckDlgButton(h,FULL_SCOPE,flow.full?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(h,NOTICE_SCOPE,flow.notices && !flow.full?BST_CHECKED:BST_UNCHECKED);
        enabled(h,NOTICE_SCOPE,!flow.full);
        send(h,VERIFY_CODE,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,OAUTH_FIELD,EM_SETCUEBANNER,TRUE,(LPARAM)L"OAuth Client ID");
        set(h,OAUTH_FIELD,wide(flow.client));
        if(flow.automatic && !flow.client.empty())PostMessageW(h,WM_COMMAND,IDOK,0);
        if(flow.client.empty())set(h,INFO,L"此版本尚未绑定 OAuth App。可先注册应用，或返回使用个人访问令牌。");
        return TRUE;
    }
    if(!state)return FALSE;
    auto& f=*state;
    if(msg==WM_COMMAND && LOWORD(w)==FULL_SCOPE) {
        bool full=IsDlgButtonChecked(h,FULL_SCOPE)==BST_CHECKED;
        if(full)CheckDlgButton(h,NOTICE_SCOPE,BST_UNCHECKED);
        enabled(h,NOTICE_SCOPE,!full);
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==REGISTER_APP) {
        browser(h,"https://github.com/settings/applications/new");return TRUE;
    }
    if(f.web && msg==WM_COMMAND && LOWORD(w)==IDOK) {
        browser(h,f.url);return TRUE;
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
                enabled(h,IDOK,false);
            }
        }
        return TRUE;
    }
    auto fail=[&](const std::wstring& message) {
        KillTimer(h,5);f.device.clear();set(h,VERIFY_CODE,L"");set(h,INFO,message);
        set(h,IDOK,L"重新获取");enabled(h,IDOK,true);enabled(h,OAUTH_FIELD,true);enabled(h,FULL_SCOPE,true);enabled(h,NOTICE_SCOPE,IsDlgButtonChecked(h,FULL_SCOPE)!=BST_CHECKED);
    };
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL){
        if(f.task.valid())jobs.push_back({0,std::move(f.task)});
        EndDialog(h,IDCANCEL);return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK){
        if(!f.device.empty()){browser(h,"https://github.com/login/device");return TRUE;}
        if(f.task.valid())return TRUE;
        f.client=readField(h,OAUTH_FIELD);
        enabled(h,IDOK,false);enabled(h,OAUTH_FIELD,false);enabled(h,FULL_SCOPE,false);enabled(h,NOTICE_SCOPE,false);
        set(h,INFO,L"正在请求设备码…");
        f.task=request(f.route,{{"op","deviceStart"},{"client",f.client},{"privateRepos",IsDlgButtonChecked(h,FULL_SCOPE)==BST_CHECKED},{"notifications",IsDlgButtonChecked(h,NOTICE_SCOPE)==BST_CHECKED}});
        SetTimer(h,5,150,nullptr);return TRUE;
    }
    if(msg!=WM_TIMER)return FALSE;
    auto now=GetTickCount64();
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
            set(h,INFO,L"记住设备码，打开 GitHub 输入并确认，随后返回此窗口。请勿转发设备码。");
            set(h,IDOK,L"打开 GitHub");enabled(h,IDOK,true);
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
    bool save=false,quick=false;
    int index=-1;
};
#include "directory.inc"

void enableFields(HWND h, bool ready) {
    bool proxy = send(h,PROXY_MODE,CB_GETCURSEL)>0;
    for (int id:{SERVER,PORT_INPUT,USER_INPUT,PASS_INPUT}) enabled(h,id,ready&&proxy);
    for (int id:{IDOK,PROFILE_NOTE,PROFILE_GROUP,ROUTE_PICK,TEST_BUTTON,OAUTH_LOGIN,DEVICE_LOGIN,WEB_SCOPE,NOTICE_SCOPE,TOKEN_INPUT,PROXY_MODE,DELETE_ACCOUNT,SSH_MODE,SSH_REPO,SSH_KEY,SSH_CERT,SSH_CLEAR,SSH_PHRASE}) enabled(h,id,ready);
    enabled(h,NOTICE_SCOPE,ready && IsDlgButtonChecked(h,WEB_SCOPE)!=BST_CHECKED);
}
INT_PTR CALLBACK editProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto e=reinterpret_cast<Editor*>(GetWindowLongPtrW(h,DWLP_USER));
    if (msg==WM_INITDIALOG) {
        e=reinterpret_cast<Editor*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        const auto& p=e->data;
        CheckDlgButton(h,SSH_MODE,p.contains("sshRepo")?BST_CHECKED:BST_UNCHECKED);
        ShowWindow(GetDlgItem(h,SSH_MODE),e->index<0?SW_SHOW:SW_HIDE);
        send(h,SSH_REPO,EM_SETCUEBANNER,TRUE,(LPARAM)L"仓库 owner/repo");
        send(h,SSH_PHRASE,EM_SETCUEBANNER,TRUE,(LPARAM)L"私钥口令（可选）");
        set(h,SSH_REPO,wide(p.value("sshRepo","")));
        set(h,SSH_PHRASE,wide(p.value("sshPass","")));
        set(h,TOKEN_INPUT,wide(p.value("token","")));
        updateMode(h,p);
        set(h,PROFILE_NOTE,wide(p.value("note","")));
        set(h,PROFILE_GROUP,wide(p.value("group","")));
        for(auto name:{L"直接连接",L"HTTP",L"SOCKS5"}) send(h,PROXY_MODE,CB_ADDSTRING,0,(LPARAM)name);
        fillRoute(h,p,true);
        ShowWindow(GetDlgItem(h,DELETE_ACCOUNT),e->index<0?SW_HIDE:SW_SHOW);
        enableFields(h,true);
        if(e->quick) PostMessageW(h,WM_COMMAND,OAUTH_LOGIN,0);
        if(e->index>=0) SetWindowTextW(h,(L"账号设置  ·  "+wide(display(p))).c_str());
        return TRUE;
    }
    if(!e) return FALSE;
    if (msg==WM_COMMAND) {
        switch(LOWORD(w)) {
        case ROUTE_PICK: openRoutes(h,true);enableFields(h,true);return TRUE;
        case WEB_SCOPE: {
            bool full=IsDlgButtonChecked(h,WEB_SCOPE)==BST_CHECKED;
            if(full)CheckDlgButton(h,NOTICE_SCOPE,BST_UNCHECKED);
            enabled(h,NOTICE_SCOPE,!full);return TRUE;
        }
        case SSH_MODE: updateMode(h,e->data);return TRUE;
        case SSH_KEY: case SSH_CERT: pickSsh(h,e->data,LOWORD(w)==SSH_CERT);return TRUE;
        case SSH_CLEAR: e->data.erase("sshCert");updateMode(h,e->data);return TRUE;
        case PROXY_MODE: if(HIWORD(w)==CBN_SELCHANGE) enableFields(h,true);return TRUE;
        case IDCANCEL:
            if(e->task.valid()) jobs.push_back({0,std::move(e->task)});
            EndDialog(h,IDCANCEL);return TRUE;
        case DELETE_ACCOUNT:
            if (MessageBoxW(h,L"从本机移除此账号？",L"MyGitHub",MB_YESNO|MB_ICONQUESTION)==IDYES) {
                try {
                    if(!e->data.contains("sshRepo")) {
                        std::filesystem::remove(vault::file(e->data,placesFolder()));
                        places.erase(e->data.value("id",""));
                    }
                    std::filesystem::remove(vault::file(e->data));
                    EndDialog(h,DELETE_ACCOUNT);
                } catch (...) {set(h,INFO,L"无法删除本机凭据");}
            }
            return TRUE;
        case IDOK: case TEST_BUTTON: case DEVICE_LOGIN: case OAUTH_LOGIN: {
            if(e->task.valid()) return TRUE;
            int m=static_cast<int>(send(h,PROXY_MODE,CB_GETCURSEL));
            e->save=LOWORD(w)==IDOK;
            auto& p=e->data;
            if(IsDlgButtonChecked(h,SSH_MODE)==BST_CHECKED){
                if(LOWORD(w)==OAUTH_LOGIN || LOWORD(w)==DEVICE_LOGIN)return TRUE;
                p.erase("token");p.erase("client");
                p["sshRepo"]=readField(h,SSH_REPO);p["sshPass"]=readField(h,SSH_PHRASE);
            } else {
                for(auto name:{"sshRepo","sshKey","sshCert","sshPass"})p.erase(name);
                p["token"]=readField(h,TOKEN_INPUT);
            }
            p["mode"]=m==1?"http":m==2?"socks5":"direct";
            p["host"]=m?readField(h,SERVER):"";
            p["user"]=m?readField(h,USER_INPUT):"";
            p["password"]=m?readField(h,PASS_INPUT):"";
            p["port"]=m?GetDlgItemInt(h,PORT_INPUT,nullptr,FALSE):0;
            p["group"]=readField(h,PROFILE_GROUP);
            p["note"]=readField(h,PROFILE_NOTE);
            if(e->save && e->index>=0) {
                auto updated=accounts.at(e->index);
                updated["group"]=p.at("group");updated["note"]=p.at("note");
                if(p==updated) {
                    try {vault::save(updated);EndDialog(h,IDOK);}
                    catch(...) {set(h,INFO,L"无法保存分组与备注");}
                    return TRUE;
                }
            }
            if(LOWORD(w)==OAUTH_LOGIN || LOWORD(w)==DEVICE_LOGIN) {
                DeviceFlow flow;
                flow.automatic=LOWORD(w)==OAUTH_LOGIN;
                flow.full=IsDlgButtonChecked(h,WEB_SCOPE)==BST_CHECKED;
                flow.notices=IsDlgButtonChecked(h,NOTICE_SCOPE)==BST_CHECKED;
                flow.web=flow.automatic && !mygh::exchangeOrigin().empty();
                flow.client=mygh::defaultClient();
                if(flow.client.empty())flow.client=p.value("client","");
                if(flow.client.empty())for(const auto& account:accounts) {
                    flow.client=account.value("client","");
                    if(!flow.client.empty())break;
                }
                flow.route=p;flow.route.erase("token");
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
        if(!r.value("ok",false)) {set(h,INFO,wide(r.value("error","")));return TRUE;}
        set(h,INFO,L"已连接  ·  "+wide(r.value("login",""))+L"  ·  "+std::to_wstring(r.value("ms",0))+L" ms");
        if(e->save) {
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

struct Import {
    std::string bytes;
    std::vector<Json> available;
    Json selectedProfile;
};
INT_PTR CALLBACK restoreProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG) {
        SetWindowLongPtrW(h,DWLP_USER,l);
        send(h,PASS_INPUT,EM_SETLIMITTEXT,0);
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
    auto pw=readField(h,PASS_INPUT);
    set(h,PASS_INPUT,L"");
    try {
        auto profiles=mygh::readBackup(state.bytes,pw);
        SecureZeroMemory(pw.data(),pw.size());
        for(auto& p:profiles) {
            if(std::any_of(accounts.begin(),accounts.end(),[&](auto& a){return a.at("id")==p.at("id");}))continue;
            auto name=wide(display(p)+" · "+p.value("mode","direct"));
            send(h,ACCOUNTS,CB_ADDSTRING,0,(LPARAM)name.c_str());
            state.available.push_back(std::move(p));
        }
        if(state.available.empty()){set(h,INFO,L"所有档案均已存在");return TRUE;}
        enabled(h,PASS_INPUT,false);enabled(h,ACCOUNTS,true);
        send(h,ACCOUNTS,CB_SETCURSEL,0);set(h,IDOK,L"核对档案");set(h,INFO,L"已跳过本机已有的账号");
    } catch(...) {
        SecureZeroMemory(pw.data(),pw.size());
        set(h,INFO,L"密码错误或备份无效");
    }
    return TRUE;
}
void reset(HWND h) {
    waitingForReadme=false;
    ++generation;
    send(h,ITEMS,LB_RESETCONTENT);
    rows=Json::array();
    detail(h,"");
    set(h,FIND_TERM,L"");
    arrange(h);
}
void refresh(HWND h) {
    reset(h);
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
        set(h,STATUS,L"使用左侧「添加」连接第一个账号");
        detail(h,"开始使用 MyGitHub\n\n使用 GitHub 官网账号密码或个人访问令牌登录。也可通过 SSH 私钥和证书查看仓库分支。\n\n可为每个账号选择直连、HTTP 或 SOCKS5 代理。凭据加密保存在这台电脑。");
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
    set(h,STATUS,L"正在加载…");
    if(jobs.size()>=6){set(h,STATUS,L"请求较多，请稍后刷新");return;}
    jobs.push_back({generation,request(p,q)});
}
void remember(HWND h) {
    if(selected<0 || history.empty())return;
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
void selectAccount(HWND h,int i) {
    selected=i;
    send(h,ACCOUNTS,CB_RESETCONTENT);
    for(const auto& p:accounts) send(h,ACCOUNTS,CB_ADDSTRING,0,(LPARAM)wide(display(p)).c_str());
    if(i>=0)send(h,ACCOUNTS,CB_SETCURSEL,i);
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
    if(i>=0 && !accounts[i].contains("sshRepo"))home(h,WORKBENCH,{{"op","home"}});
    else home(h,NAV,{{"op","repos"}});
}
auto& draftsForCurrentAccount() {
    return workspaces[accounts.at(selected).at("id").get<std::string>()].drafts;
}
std::string draftKey(const Json& q) {
    return q.value("repo","")+"#"+q.value("number","")+"/"+q.value("action","compose")+"/"+q.value("sha","");
}
INT_PTR CALLBACK composeProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto e=reinterpret_cast<Editor*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        SetWindowLongPtrW(h,DWLP_USER,l);
        e=reinterpret_cast<Editor*>(l);
        set(h,INFO,wide("@"+accounts[selected].value("login","")+"   →   "+e->data.value("target",e->data.value("repo",""))));
        auto& drafts=draftsForCurrentAccount();
        auto saved=drafts.find(draftKey(e->data));
        if(saved!=drafts.end()){
            set(h,SUBJECT_INPUT,saved->second.first);
            set(h,BODY_INPUT,saved->second.second);
        }
        if(e->data.value("op","")=="mutate") {
            auto caption=wide(e->data.value("label",""));
            auto hint=wide(e->data.value("input",""));
            SetWindowTextW(h,caption.c_str());
            set(h,IDOK,L"继续");
            ShowWindow(GetDlgItem(h,SUBJECT_INPUT),SW_HIDE);
            if(hint.empty()) {
                ShowWindow(GetDlgItem(h,BODY_INPUT),SW_HIDE);
                set(h,INFO,text(h,INFO)+L"\r\n"+caption+L" · 继续后请核对账号及目标");
            } else {
                set(h,INFO,text(h,INFO)+L"\r\n"+hint);
                SetFocus(GetDlgItem(h,BODY_INPUT));return FALSE;
            }
            return TRUE;
        }
        send(h,SUBJECT_INPUT,EM_SETCUEBANNER,TRUE,(LPARAM)L"标题");
        send(h,BODY_INPUT,EM_SETCUEBANNER,TRUE,(LPARAM)L"问题描述");
        return TRUE;
    }
    if(!e)return FALSE;
    if(msg==WM_COMMAND && LOWORD(w)==IDCANCEL) {
        if(!e->task.valid()) {
            auto title=text(h,SUBJECT_INPUT),body=text(h,BODY_INPUT);
            auto& drafts=draftsForCurrentAccount();
            auto key=draftKey(e->data);
            if(title.empty() && body.empty()) drafts.erase(key);
            else drafts[key]={std::move(title),std::move(body)};
            EndDialog(h,IDCANCEL);
        }
        return TRUE;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK && !e->task.valid()) {
        auto& q=e->data;
        q["title"]=readField(h,SUBJECT_INPUT);q["body"]=readField(h,BODY_INPUT);
        if(q.value("op","")!="mutate")q["op"]="createIssue";
        q["confirmedId"]=accounts[selected].at("id");
        auto confirm=wide("@"+accounts[selected].value("login","")+"  →  "+q.value("target",q.value("repo",""))+
            "\n确认"+q.value("label","发布 Issue")+"？\n"+q.value("title","")+"\n"+q.value("body","").substr(0,500));
        if(MessageBoxW(h,confirm.c_str(),L"核对操作",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return TRUE;
        for(int id:{IDOK,IDCANCEL,SUBJECT_INPUT,BODY_INPUT})enabled(h,id,false);
        e->task=request(accounts[selected],q);SetTimer(h,3,100,nullptr);
        return TRUE;
    }
    if(msg==WM_TIMER && e->task.valid() && e->task.wait_for(0s)==std::future_status::ready) {
        auto r=e->task.get();KillTimer(h,3);
        if(r.value("ok",false)) {
            draftsForCurrentAccount().erase(draftKey(e->data));
            detail(GetParent(h),r.value("url",""));EndDialog(h,IDOK);
        }
        else {
            for(int id:{IDOK,IDCANCEL,SUBJECT_INPUT,BODY_INPUT})enabled(h,id,true);
            MessageBoxW(h,wide(r.value("error","")+"。若网络中断，请先确认是否已发布。").c_str(),L"MyGitHub",MB_ICONWARNING);
        }
        return TRUE;
    }
    return FALSE;
}
void selectItem(HWND h,bool open) {
    waitingForReadme=false;
    auto i=send(h,ITEMS,LB_GETCURSEL);
    if(i<0 || (size_t)i>=rows.size())return;
    auto& row=rows.at(static_cast<size_t>(i));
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
                if((action=="cancel" || action=="rerun") && history.size()>1)history.pop_back();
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
        if(!savePlace(h,p,history.back().value("repo",""),false))status+=L" · 未保存最近访问";
    }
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
    if(history.empty() || selected<0 || reader.active)return -1;
    auto& page=history.back();
    auto op=page.value("op","");
    if(std::find(std::begin(sections),std::end(sections),op)==std::end(sections))return -1;
    for(int i=static_cast<int>(history.size())-1;i>=0;--i)
        if(history[i].value("op","")=="repo" && history[i].value("repo","")==page.value("repo",""))return i;
    return -1;
}
int splitPercent=42,splitStart=0,splitWidth=1;
RECT divider{};
bool dragging=false;
void arrange(HWND h) {
    RECT r{};GetClientRect(h,&r);
    RECT anchor{};GetWindowRect(GetDlgItem(h,BACK_BUTTON),&anchor);
    MapWindowPoints(HWND_DESKTOP,h,(POINT*)&anchor,2);
    int x=anchor.left, margin=x/10, y=anchor.bottom+margin, b=anchor.right-x;
    int usable=r.right-x-margin, height=r.bottom-y-3*margin;
    auto place=[&](int id,int left,int top,int width,int ht){MoveWindow(GetDlgItem(h,id),left,top,width,ht,TRUE);};
    // Keep account and proxy actions reachable in a short window.
    int railLeft=margin,railWidth=x-2*margin;
    RECT addButton{};GetWindowRect(GetDlgItem(h,NEW_ACCOUNT),&addButton);
    MapWindowPoints(HWND_DESKTOP,h,(POINT*)&addButton,2);
    int railTop=addButton.bottom+margin/2;
    int railHeight=std::max(1,(static_cast<int>(r.bottom)-railTop-margin)/12);
    int row=0;
    auto side=[&](int id){
        place(id,railLeft,railTop+row*railHeight,railWidth,railHeight-2);++row;
    };
    side(QUICK_LOGIN);side(WORKBENCH);
    for(int i=NAV;i<NAV+5;++i)side(i);
    for(int id:{ACCOUNT_CENTER,ROUTE_CENTER,AUTHORIZE,EXPORT_ZIP,IMPORT_ZIP})side(id);
    place(HEADING,x,margin,usable,anchor.top-margin);
    const int buttons[]={OPEN_ROW,RELOAD,SEARCH};
    for (int i=0;i<3;++i)place(buttons[i],x+usable-b-i*(b+5),anchor.top,b,anchor.bottom-anchor.top);
    place(QUERY,x+b+8,anchor.top,usable-4*b-24,anchor.bottom-anchor.top);
    bool tabs=overviewIndex()>=0;
    auto visible=[&](int id,bool see){ShowWindow(GetDlgItem(h,id),see?SW_SHOWNA:SW_HIDE);};
    int barHeight=anchor.bottom-anchor.top;
    for(int i=0;i<7;i++) {
        int id=REPO_TAB+i;
        visible(id,tabs);
        if(tabs) {
            place(id,x+usable*i/7,y,usable/7-3,barHeight);
            enabled(h,id,history.back().value("op","")!=sections[i]);
        }
    }
    int count=0;
    for(int id:{FIND_NEXT,GO_LINE,COPY_TEXT,SOURCE_MODE}) {
        bool see=reader.active && (id!=SOURCE_MODE || !reader.parts.empty()) && (id!=GO_LINE || reader.source);
        visible(id,see);
        if(see)++count;
    }
    visible(FIND_TERM,reader.active);
    if(reader.active) {
        int width=std::min(usable/6,MulDiv(108,GetDpiForWindow(h),96));
        place(FIND_TERM,x,y,usable-count*width-4,barHeight);
        for(int id:{FIND_NEXT,GO_LINE,COPY_TEXT,SOURCE_MODE})
            if((id!=SOURCE_MODE || !reader.parts.empty()) && (id!=GO_LINE || reader.source))
                place(id,x+usable-width*count--,y,width-3,barHeight);
    }
    if(tabs || reader.active){y+=barHeight+margin/2;height-=barHeight+margin/2;}
    splitStart=x;splitWidth=std::max(1,usable);
    int split=reader.active?0:usable*splitPercent/100;
    int gap=reader.active?0:std::max(7,margin/2);
    int gutter=reader.active && reader.source?MulDiv(64,GetDpiForWindow(h),96):0;
    visible(ITEMS,!reader.active);
    visible(GUTTER,gutter>0);
    divider={x+split,y,x+split+gap,y+height};
    place(ITEMS,x,y,split,height);
    place(GUTTER,x,y,gutter,height);
    place(DETAIL,x+split+gap+gutter,y,usable-split-gap-gutter,height);
    place(STATUS,x,y+height+margin/2,usable,margin*2);
}

LRESULT CALLBACK keyProc(HWND item,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    auto h=GetParent(item);
    int id=GetDlgCtrlID(item);
    if(msg==WM_GETDLGCODE && w==VK_RETURN && (id==QUERY || id==FIND_TERM || id==ITEMS))
        return DLGC_WANTMESSAGE|DefSubclassProc(item,msg,w,l);
    if(msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) {
        bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
        if(ctrl && w=='K'){SetFocus(GetDlgItem(h,QUERY));send(h,QUERY,EM_SETSEL,0,-1);return 0;}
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
    auto result=DefSubclassProc(item,msg,w,l);
    if(id==DETAIL && reader.active && reader.source &&
       (msg==WM_PAINT || msg==WM_VSCROLL || msg==WM_MOUSEWHEEL || msg==WM_KEYDOWN || msg==EM_SCROLLCARET))
        InvalidateRect(GetDlgItem(h,GUTTER),nullptr,FALSE);
    return result;
}
BOOL CALLBACK installKeys(HWND item,LPARAM) {
    SetWindowSubclass(item,keyProc,1,0);return TRUE;
}
bool overDivider(HWND h) {
    POINT pt{};GetCursorPos(&pt);ScreenToClient(h,&pt);
    return PtInRect(&divider,pt);
}

INT_PTR CALLBACK mainProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    switch(msg) {
    case WM_INITDIALOG: {
        BOOL useDark=dark;
        DwmSetWindowAttribute(h,20,&useDark,sizeof(useDark));
        int dpi=GetDpiForWindow(h);
        heading=CreateFontW(-MulDiv(19,dpi,96),0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
        mono=CreateFontW(-MulDiv(14,dpi,96),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Consolas");
        for(int id:{BRAND,HEADING})send(h,id,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,QUERY,EM_SETCUEBANNER,TRUE,(LPARAM)L"搜索 GitHub 仓库");
        send(h,DETAIL,EM_EXLIMITTEXT,0,16*1024*1024);
        send(h,DETAIL,EM_SETBKGNDCOLOR,0,surface);
        send(h,FIND_TERM,EM_SETCUEBANNER,TRUE,(LPARAM)L"输入文字或行号");
        EnumChildWindows(h,installKeys,0);
        try {loadPlaces();}catch(...){set(h,STATUS,L"无法加载本机仓库记录");}
        send(h,ITEMS,LB_SETITEMHEIGHT,0,MulDiv(43,dpi,96));
        try { accounts=vault::load(); }
        catch(...){MessageBoxW(h,L"无法解锁账号记录，请检查本机凭据",L"MyGitHub",MB_ICONWARNING);}
        selectAccount(h,accounts.empty()?-1:0);
        if(!vault::unavailable.empty())MessageBoxW(h,
            (std::to_wstring(vault::unavailable.size())+L" 个档案无法读取，其他账号仍可使用。请重新登录或恢复备份。原加密记录会保留。").c_str(),
            L"部分档案不可用",MB_ICONWARNING);
        arrange(h);SetTimer(h,1,100,nullptr);
        return TRUE;
    }
    case WM_SETCURSOR:
        if((HWND)w==h && overDivider(h)){SetCursor(LoadCursorW(nullptr,IDC_SIZEWE));return TRUE;}
        return FALSE;
    case WM_LBUTTONDOWN:
        if(overDivider(h)){dragging=true;SetCapture(h);return TRUE;}
        return FALSE;
    case WM_MOUSEMOVE:
        if(dragging) {
            int position=static_cast<short>(LOWORD(l));
            splitPercent=std::clamp(100*(position-splitStart)/splitWidth,24,72);
            arrange(h);return TRUE;
        }
        return FALSE;
    case WM_CAPTURECHANGED:dragging=false;return FALSE;
    case WM_LBUTTONUP:
        if(dragging){dragging=false;ReleaseCapture();return TRUE;}
        return FALSE;
    case WM_GETMINMAXINFO: {
        auto mm=(MINMAXINFO*)l;
        mm->ptMinTrackSize={MulDiv(820,GetDpiForWindow(h),96),MulDiv(530,GetDpiForWindow(h),96)};
        return TRUE;
    }
    case WM_SIZE: if(GetDlgItem(h,DETAIL) && w!=SIZE_MINIMIZED)arrange(h);return TRUE;
    case WM_CTLCOLORDLG:return (INT_PTR)rail;
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC dc=(HDC)w;int id=GetDlgCtrlID((HWND)l);
        const bool field=id==DETAIL || msg!=WM_CTLCOLORSTATIC;
        SetTextColor(dc,id==BRAND?accent:ink);
        SetBkColor(dc,field?surface:canvas);
        return (INT_PTR)(field?paper:rail);
    }
    case WM_MEASUREITEM: ((MEASUREITEMSTRUCT*)l)->itemHeight=42;return TRUE;
    case WM_DRAWITEM: {
        auto& d=*(DRAWITEMSTRUCT*)l;
        if(d.CtlID==GUTTER){reader.gutter(h,d);return TRUE;}
        bool lb=d.CtlID==ITEMS;
        if(lb && d.itemID>=rows.size())return TRUE;
        bool active=lb ? (d.itemState&ODS_SELECTED)!=0 : (static_cast<int>(d.CtlID)==nav || (d.itemState&ODS_SELECTED));
        RECT r=d.rcItem;auto dc=d.hDC;
        auto line=lb?wide(rows.at(d.itemID).value("title","")):text(h,d.CtlID);
        FillRect(dc,&r,lb?paper:rail);
        if(active) {
            auto brush=CreateSolidBrush(highlight);
            auto old=SelectObject(dc,brush),pen=SelectObject(dc,GetStockObject(NULL_PEN));
            RoundRect(dc,r.left+1,r.top+2,r.right-1,r.bottom-2,12,12);
            SelectObject(dc,pen);SelectObject(dc,old);DeleteObject(brush);
        }
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,active?accent:ink);
        r.left+=13;r.right-=8;
        if(lb) {
            auto sub=wide(rows.at(d.itemID).value("detail","").substr(0,180));
            sub=sub.substr(0,sub.find_first_of(L"\r\n"));
            if(!sub.empty()) {
                RECT bottom=r;
                r.bottom=bottom.top=(r.top+r.bottom)/2;
                SetTextColor(dc,muted);
                DrawTextW(dc,sub.c_str(),-1,&bottom,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
                SetTextColor(dc,active?accent:ink);
            }
        }
        DrawTextW(dc,line.c_str(),-1,&r,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
        return TRUE;
    }
    case WM_TIMER:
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
    case WM_COMMAND: {
        int id=LOWORD(w);
        if(id==IDCANCEL){EndDialog(h,0);return TRUE;}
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
            if(id==COPY_TEXT){reader.copy(h);return TRUE;}
            if(id==SOURCE_MODE){reader.display(h,!reader.source);arrange(h);return TRUE;}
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
                Editor e;e.data=std::move(state.selectedProfile);
                if(DialogBoxParamW(app,MAKEINTRESOURCEW(ACCOUNT),h,editProc,(LPARAM)&e)==IDOK) {
                    accounts.push_back(e.data);selectAccount(h,static_cast<int>(accounts.size())-1);
                }
            }
            return TRUE;
        }
        if(id==EXPORT_ZIP && !accounts.empty()){
            if(DialogBoxW(app,MAKEINTRESOURCEW(ZIP_DIALOG),h,zipProc)==IDOK)set(h,STATUS,L"已保存加密 ZIP，请妥善保管密码");
            return TRUE;
        }
        if(id==AUTHORIZE && selected>=0){DialogBoxW(app,MAKEINTRESOURCEW(AUTHORIZE_DIALOG),h,authorizeProc);return TRUE;}
        if(id==ROUTE_CENTER){openRoutes(h,false);return TRUE;}
        int editIndex=selected;
        if(id==ACCOUNT_CENTER) {
            Directory d;
            auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(DIRECTORY_DIALOG),h,directoryProc,(LPARAM)&d);
            if(result==IDOK && d.choice>=0){remember(h);selectAccount(h,d.choice);return TRUE;}
            if(result!=EDIT_ACCOUNT || d.choice<0)return TRUE;
            id=EDIT_ACCOUNT;editIndex=d.choice;
        }
        if(id==NEW_ACCOUNT || id==EDIT_ACCOUNT || id==QUICK_LOGIN){
            remember(h);
            Editor e;
            e.quick=id==QUICK_LOGIN;
            e.index=id==EDIT_ACCOUNT?editIndex:-1;
            e.data=e.index<0?Json::object():accounts.at(e.index);
            auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(ACCOUNT),h,editProc,(LPARAM)&e);
            if(result==IDOK){
                if(e.index<0){e.index=static_cast<int>(accounts.size());accounts.push_back(e.data);}
                else accounts[e.index]=e.data;
                selectAccount(h,id==EDIT_ACCOUNT && selected>=0?selected:e.index);
            } else if(result==DELETE_ACCOUNT) {
                workspaces.erase(accounts.at(e.index).at("id").get<std::string>());
                accounts.erase(accounts.begin()+e.index);
                selectAccount(h,accounts.empty()?-1:selected==e.index?0:selected>e.index?selected-1:selected);
            }
        } else if(id==ACCOUNTS && HIWORD(w)==CBN_SELCHANGE) {
            remember(h);
            selectAccount(h,static_cast<int>(send(h,ACCOUNTS,CB_GETCURSEL)));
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
    DWORD light=1,size=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    dark=light==0;
    canvas=dark?RGB(13,17,23):RGB(243,246,251);
    surface=dark?RGB(22,29,39):RGB(255,255,255);
    ink=dark?RGB(237,243,250):RGB(23,39,59);
    accent=dark?RGB(145,191,255):RGB(16,85,183);
    highlight=dark?RGB(26,51,84):RGB(219,234,254);
    muted=dark?RGB(163,181,204):RGB(82,105,129);
    rail=CreateSolidBrush(canvas);paper=CreateSolidBrush(surface);
    auto result=DialogBoxW(instance,MAKEINTRESOURCEW(MAIN),nullptr,mainProc);
    transfer.cancel=true;
    if(transfer.task.valid())transfer.task.wait();
    jobs.clear();
    for (HGDIOBJ obj : { (HGDIOBJ)rail,(HGDIOBJ)paper,(HGDIOBJ)heading,(HGDIOBJ)mono })DeleteObject(obj);
    return result==-1?1:0;
}
