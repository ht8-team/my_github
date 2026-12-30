#include "../windows/integrations.hpp"
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
using namespace integrations;
int wmain(int argc,wchar_t** argv) {
    // Run a real Unicode round trip through CreateProcess and the MSVC CRT.
    auto program=fs::absolute(argv[0]);
    if(argc==2) {
        fs::path received=argv[1];
        if(fs::current_path()!=program.parent_path())return 41;
        wchar_t expected[32768]{};
        if(!GetEnvironmentVariableW(L"MYGH_EXPECTED_TARGET",expected,32768) || received.native()!=expected)return 42;
        if(received==received.root_path())return 0;
        if(received.filename()!=L"工具 & notes (1) %HOME% !.cpp" || !fs::is_regular_file(received))return 44;
        return 0;
    }
    if(argc!=1)return 43;
    auto folder=fs::temp_directory_path()/(L"mygh integration "+std::to_wstring(GetCurrentProcessId()));
    if(!fs::create_directory(folder))return 1;
    struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{folder};
    auto target=folder/L"工具 & notes (1) %HOME% !.cpp";
    std::ofstream(target)<<"fixture\n";
    auto fake=folder/L"Microsoft VS Code"/L"Code.exe";
    fs::create_directory(fake.parent_path());
    fs::copy_file(program,fake);
    auto editors=discover({folder,folder});
    if(editors.size()!=1 || resolve(editors,{}).program!=fake ||
       resolve(editors,program).program!=program || resolve({},{}).program!=fs::path{})return 2;
    // The CI checkout and the temporary editor can be on different drives.
    for(auto path:{target,program.root_path(),fake.root_path()}) {
        if(!SetEnvironmentVariableW(L"MYGH_EXPECTED_TARGET",path.c_str()))return 9;
        auto launch=openEditor(fake,path);
        auto child=launch.start();
        if(!child)return 3;
        auto wait=WaitForSingleObject(child,10000);
        DWORD result{};
        bool ok=wait==WAIT_OBJECT_0 && GetExitCodeProcess(child,&result) && !result;
        CloseHandle(child);
        if(!ok){std::cerr<<"Editor child failed: "<<result<<std::endl;return 4;}
    }
    for(auto invalid:{L"code.exe",L"C:code.exe",L"C:\\code.cmd",L"\\\\server\\share\\code.exe",
                      L"C:\\tools\\file:code.exe",L"C:\\bad\"program.exe"})
        if(localProgram(invalid))return 5;
    if(!openEditor(fake,L"relative").command.empty() || !openEditor(fake,L"C:\\one\" two").command.empty())return 6;
    for(bool cmd:{false,true}) {
        auto launch=openTerminal(folder,cmd);
        if(!installed(launch.program) || launch.directory!=folder || launch.flags!=CREATE_NEW_CONSOLE ||
           launch.command.find(folder.wstring())!=launch.command.npos ||
           !launch.command.ends_with(cmd?L" /D":L" -NoLogo -NoProfile"))return 7;
    }
    for(auto file:{L"画像.PnG",L"read me.md",L"clip.MP4",L"demo.WAV",L"info.txt",L"说明.pdf"})
        if(!defaultDocument(file))return 10;
    for(auto file:{L"install.exe",L"music.mp3.lnk",L"run.ps1",L"link.URL",L"setup.cmd",L"start.bat",
                   L"deploy.sh",L"run.js",L"task.vbs",L"setup.msi",L"README",L"unknown.bin",L"image.png."})
        if(defaultDocument(file))return 11;
    fs::remove(fake);
    if(openEditor(fake,target).start()!=nullptr || !discover({folder}).empty())return 8;
    std::cout<<"External editor and terminal paths passed\n";
}
