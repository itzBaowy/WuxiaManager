#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>

int wmain(int argc, wchar_t** argv) {
    std::wstring event, data;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::wstring(argv[i]) == L"--update-ready-event") event = argv[++i];
        else if (std::wstring(argv[i]) == L"--data-dir") data = argv[++i];
    }
    wchar_t path[32768]{}, crash[64]{}, hang[64]{};
    GetModuleFileNameW(nullptr, path, 32768);
    auto version = std::filesystem::path(path).parent_path().filename().wstring();
    GetEnvironmentVariableW(L"BHL_FIXTURE_CRASH_VERSION", crash, 64);
    GetEnvironmentVariableW(L"BHL_FIXTURE_HANG_VERSION", hang, 64);
    if (version == crash) return 7;
    if (version == hang) { Sleep(4000); return 8; }
    if (event.empty() || data.empty()) return 2;
    std::filesystem::create_directories(data);
    std::wofstream out(std::filesystem::path(data) / L"fixture.txt");
    out << GetCommandLineW(); out.close();
    HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, event.c_str());
    if (!e) return 3;
    SetEvent(e); CloseHandle(e); Sleep(150); return 0;
}
