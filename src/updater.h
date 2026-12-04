#pragma once
#include <windows.h>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
#include <atomic>

namespace update {
namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
struct Manifest {
    std::string version, url, sha256;
    unsigned long long size{};
};
struct Options {
    fs::path source, cache, data;
    std::string feed; // Optional explicit feed for an in-app check; launcher uses updater.ini.
    Bytes publicKey;
    std::vector<std::wstring> arguments;
    std::atomic_bool* cancel{};
    std::function<void(const std::wstring&, int)> progress;
    bool allowLoopback{}; // Only enabled by the separate integration test executable.
    DWORD readyTimeout{15000};
};
struct Result {
    std::string version, outcome, warning;
    DWORD pid{};
};
Bytes Read(const fs::path& path, size_t limit);
void Write(const fs::path& path, const Bytes& bytes);
std::string Hash(const Bytes& bytes);
std::string FileHash(const fs::path& path);
void Verify(const Bytes& manifest, const Bytes& signature, const Bytes& publicKey);
Manifest Parse(const Bytes& bytes);
int Compare(const std::string& a, const std::string& b);
std::wstring Quote(const std::wstring& value);
bool AllowedUrl(const std::string& url, bool loopback);
Result Inspect(const Options& options, const std::string& currentVersion);
Result Stage(const Options& options, const std::string& currentVersion);
Result StageLocal(const Options& options, const fs::path& package);
Bytes EmbeddedKey();
fs::path DefaultCache();
void BeginRestart(const Options& options, const std::string& version, const std::vector<DWORD>& children);
int FinishRestart(int argc, wchar_t** argv);
Result Run(const Options& options);
}
