#pragma once
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace integrations {
namespace fs=std::filesystem;
struct Editor {
    std::wstring name;
    fs::path program;
    bool operator==(const Editor&) const=default;
};
inline bool localProgram(const fs::path& path) {
    const auto& s=path.native();
    return path.is_absolute() && path.root_name().native().size()==2 &&
        s.find_first_of(L"\"\r\n")==s.npos && s.find(L'\0')==s.npos &&
        s.find(L':',2)==s.npos && _wcsicmp(path.extension().c_str(),L".exe")==0;
}
// File associations are only offered for common documents and media.
// Executable, script, shortcut and unknown extensions never reach the verb.
inline bool defaultDocument(const fs::path& path) {
    auto ext=path.extension().native();
    for(auto& c:ext)if(c>=L'A' && c<=L'Z')c+=L'a'-L'A';
    for(auto known:{L".txt",L".md",L".log",L".json",L".pdf",L".csv",
                    L".png",L".jpg",L".jpeg",L".webp",L".bmp",L".tif",L".tiff",L".gif",L".ico",L".avif",
                    L".wav",L".mp3",L".m4a",L".flac",L".ogg",L".mp4",L".mov",L".mkv",L".webm"})
        if(ext==known)return true;
    return false;
}
inline bool installed(const fs::path& path) {
    if(!localProgram(path))return false;
    DWORD attrs=GetFileAttributesW(path.c_str());
    return attrs!=INVALID_FILE_ATTRIBUTES && !(attrs&FILE_ATTRIBUTE_DIRECTORY);
}
inline fs::path knownFolder(REFKNOWNFOLDERID folder) {
    PWSTR value=nullptr;
    if(FAILED(SHGetKnownFolderPath(folder,KF_FLAG_DONT_VERIFY,nullptr,&value)))return {};
    fs::path path(value);
    CoTaskMemFree(value);
    return path;
}
// Use explicit install locations. Never search a checkout or the process PATH.
inline std::vector<Editor> discover(const std::vector<fs::path>& roots) {
    std::vector<Editor> found;
    const Editor candidates[]={
        {L"Visual Studio Code",L"Microsoft VS Code\\Code.exe"},
        {L"VS Code Insiders",L"Microsoft VS Code Insiders\\Code - Insiders.exe"},
        {L"Cursor",L"cursor\\Cursor.exe"},
        {L"Sublime Text",L"Sublime Text\\sublime_text.exe"},
        {L"Sublime Text 3",L"Sublime Text 3\\sublime_text.exe"},
        {L"Zed",L"Zed\\Zed.exe"},
        {L"Notepad++",L"Notepad++\\notepad++.exe"}
    };
    for(auto& candidate:candidates)for(auto& root:roots) {
        auto path=root/candidate.program;
        if(installed(path)){found.push_back({candidate.name,path});break;}
    }
    return found;
}
inline std::vector<Editor> detect() {
    return discover({knownFolder(FOLDERID_LocalAppData)/L"Programs",knownFolder(FOLDERID_ProgramFiles),
                     knownFolder(FOLDERID_ProgramFilesX86)});
}
inline Editor resolve(const std::vector<Editor>& editors,const fs::path& choice) {
    if(choice.empty())return editors.empty()?Editor{}:editors.front();
    for(auto& editor:editors)
        if(_wcsicmp(editor.program.c_str(),choice.c_str())==0)return editor;
    return {choice.stem().wstring(),choice};
}
// Windows paths cannot contain quotes. Double trailing backslashes before
// the closing quote so drive roots and folder names remain one argument.
inline std::wstring quotedPath(const fs::path& path) {
    const auto& value=path.native();
    auto trailing=value.size()-(value.find_last_not_of(L'\\')+1);
    return L"\""+value+std::wstring(trailing,L'\\')+L"\"";
}
struct Launch {
    fs::path program,directory;
    std::wstring command;
    DWORD flags=0;
    HANDLE start() const {
        if(!installed(program) || !directory.is_absolute() || command.empty() || command.size()>=32767)return nullptr;
        STARTUPINFOW startup{sizeof(startup)};
        PROCESS_INFORMATION child{};
        auto buffer=command;
        if(!CreateProcessW(program.c_str(),buffer.data(),nullptr,nullptr,FALSE,flags,
                           nullptr,directory.c_str(),&startup,&child))return nullptr;
        CloseHandle(child.hThread);
        return child.hProcess;
    }
};
inline Launch openEditor(const fs::path& program,const fs::path& target) {
    auto& value=target.native();
    if(!localProgram(program) || !target.is_absolute() || value.find_first_of(L"\"\r\n")!=value.npos ||
       value.find(L'\0')!=value.npos)return {};
    return {program,program.parent_path(),quotedPath(program)+L" "+quotedPath(target)};
}
inline Launch openTerminal(const fs::path& root,bool commandPrompt) {
    if(!root.is_absolute() || root.root_name().native().size()!=2)return {};
    wchar_t system[MAX_PATH]{};
    auto size=GetSystemDirectoryW(system,MAX_PATH);
    if(!size || size>=MAX_PATH)return {};
    auto program=fs::path(system)/(commandPrompt?L"cmd.exe":L"WindowsPowerShell\\v1.0\\powershell.exe");
    // The repository is the working directory, never part of a shell command.
    return {program,root,quotedPath(program)+(commandPrompt?L" /D":L" -NoLogo -NoProfile"),CREATE_NEW_CONSOLE};
}
}
