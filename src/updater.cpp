#include "updater.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <array>
#include <chrono>
#include <algorithm>
#include <stdexcept>
#include <memory>
#include <cctype>

namespace update {
namespace {
constexpr unsigned long long MaxApp = 128ull * 1024 * 1024;
struct StartupUncertain : std::runtime_error { using std::runtime_error::runtime_error; };
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void Win(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(std::string(message) + " (Windows " + std::to_string(GetLastError()) + ")");
}
struct Handle {
    HANDLE h{};
    ~Handle() { if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h); }
};
struct Http {
    HINTERNET h{};
    ~Http() { if (h) WinHttpCloseHandle(h); }
};
struct Alg {
    BCRYPT_ALG_HANDLE h{};
    explicit Alg(LPCWSTR name) { Require(BCryptOpenAlgorithmProvider(&h, name, nullptr, 0) >= 0, "Crypto provider unavailable."); }
    ~Alg() { BCryptCloseAlgorithmProvider(h, 0); }
};
struct Digest {
    Alg alg{BCRYPT_SHA256_ALGORITHM};
    BCRYPT_HASH_HANDLE h{};
    Digest() { Require(BCryptCreateHash(alg.h, &h, nullptr, 0, nullptr, 0, 0) >= 0, "Cannot create SHA256."); }
    ~Digest() { if (h) BCryptDestroyHash(h); }
    void Add(const unsigned char* p, size_t n) {
        Require(n <= MAXDWORD && BCryptHashData(h, const_cast<PUCHAR>(p), static_cast<ULONG>(n), 0) >= 0, "SHA256 failed.");
    }
    Bytes Finish() {
        Bytes out(32); Require(BCryptFinishHash(h, out.data(), 32, 0) >= 0, "SHA256 failed."); return out;
    }
};
std::string Hex(const Bytes& bytes) {
    std::string s; for (auto b : bytes) { s += "0123456789ABCDEF"[b >> 4]; s += "0123456789ABCDEF"[b & 15]; } return s;
}
std::wstring Wide(const std::string& text) {
    Require(std::all_of(text.begin(), text.end(), [](unsigned char c) { return c >= 32 && c <= 126; }), "Expected ASCII text.");
    return std::wstring(text.begin(), text.end());
}
void Cancel(const Options& o) { if (o.cancel && *o.cancel) throw std::runtime_error("Cancelled."); }
void Status(const Options& o, const std::wstring& s, int percent = -1) {
    Cancel(o); if (o.progress) o.progress(s, percent);
}
std::array<unsigned, 3> Version(const std::string& s) {
    std::array<unsigned, 3> parts{}; size_t p = 0;
    for (size_t i = 0; i < parts.size(); ++i) {
        auto start = p;
        while (p < s.size() && s[p] >= '0' && s[p] <= '9') {
            parts[i] = parts[i] * 10 + static_cast<unsigned>(s[p++] - '0');
            Require(p - start <= 4 && parts[i] <= 9999, "Invalid version.");
        }
        Require(p > start && (p - start == 1 || s[start] != '0'), "Invalid version.");
        if (i != 2) Require(p < s.size() && s[p++] == '.', "Invalid version.");
    }
    Require(p == s.size(), "Invalid version."); return parts;
}
struct Url {
    std::wstring host, path;
    INTERNET_PORT port{};
    bool secure{};
};
Url Crack(const std::string& text, bool loopback) {
    auto wide = Wide(text);
    Require(text.size() < 4096 && text.find_first_of("\r\n\\#") == std::string::npos, "Invalid URL.");
    URL_COMPONENTS c{sizeof(c)};
    c.dwHostNameLength = c.dwUrlPathLength = c.dwExtraInfoLength = c.dwUserNameLength = c.dwPasswordLength = static_cast<DWORD>(-1);
    Win(WinHttpCrackUrl(wide.c_str(), static_cast<DWORD>(wide.size()), 0, &c) != FALSE, "Invalid update URL");
    Url u{std::wstring(c.lpszHostName, c.dwHostNameLength), std::wstring(c.lpszUrlPath, c.dwUrlPathLength), c.nPort, c.nScheme == INTERNET_SCHEME_HTTPS};
    Require(!c.dwUserNameLength && !c.dwPasswordLength && !u.host.empty(), "Credentials in URL are forbidden.");
    Require(u.secure || (loopback && c.nScheme == INTERNET_SCHEME_HTTP && u.host == L"127.0.0.1"), "Update URL must use HTTPS.");
    if (c.dwExtraInfoLength) u.path.append(c.lpszExtraInfo, c.dwExtraInfoLength);
    if (u.path.empty()) u.path = L"/";
    return u;
}
Bytes Fetch(const Options& o, const std::string& url, unsigned long long limit, const fs::path& output = {}) {
    auto u = Crack(url, o.allowLoopback);
    Http session{WinHttpOpen(L"BatHoangLauncher/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    Win(session.h != nullptr, "Cannot open HTTP session");
    Win(WinHttpSetTimeouts(session.h, 3000, 5000, 8000, 8000) != FALSE, "Cannot set HTTP timeout");
    Http connection{WinHttpConnect(session.h, u.host.c_str(), u.port, 0)};
    Win(connection.h != nullptr, "Cannot connect");
    Http request{WinHttpOpenRequest(connection.h, L"GET", u.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, u.secure ? WINHTTP_FLAG_SECURE : 0)};
    Win(request.h != nullptr, "Cannot open update request");
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    Win(WinHttpSetOption(request.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect)) != FALSE, "Cannot set redirect policy");
    DWORD disable = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    Win(WinHttpSetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable)) != FALSE, "Cannot disable ambient authentication");
    Win(WinHttpSendRequest(request.h, L"Cache-Control: no-cache\r\n", static_cast<DWORD>(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) != FALSE, "Update request failed");
    Win(WinHttpReceiveResponse(request.h, nullptr) != FALSE, "Update response failed");
    DWORD status{}, len = sizeof(status);
    Win(WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX) != FALSE, "No HTTP status");
    Require(status == 200, ("Update server returned HTTP " + std::to_string(status)).c_str());
    // Also validate the final URL after redirects (GitHub assets redirect to a CDN).
    DWORD finalBytes{}; WinHttpQueryOption(request.h, WINHTTP_OPTION_URL, nullptr, &finalBytes);
    Require(finalBytes > 0 && finalBytes <= 32768, "Invalid redirect URL.");
    std::vector<wchar_t> finalUrl(finalBytes / sizeof(wchar_t) + 1);
    Win(WinHttpQueryOption(request.h, WINHTTP_OPTION_URL, finalUrl.data(), &finalBytes) != FALSE, "Cannot validate redirect");
    std::wstring finalWide(finalUrl.data());
    Require(std::all_of(finalWide.begin(), finalWide.end(), [](wchar_t c) { return c >= 32 && c <= 126; }), "Invalid redirect URL.");
    std::string finalAscii;
    for (auto c : finalWide) finalAscii += static_cast<char>(c);
    Crack(finalAscii, o.allowLoopback);
    std::ofstream file;
    if (!output.empty()) { file.open(output, std::ios::binary | std::ios::trunc); Require(!!file, "Cannot create download file."); }
    Bytes result; unsigned long long total{};
    auto started = std::chrono::steady_clock::now();
    std::array<unsigned char, 65536> buf{};
    for (;;) {
        Cancel(o);
        Require(std::chrono::steady_clock::now() - started < std::chrono::seconds(90), "Download exceeded time limit.");
        DWORD read{}; Win(WinHttpReadData(request.h, buf.data(), static_cast<DWORD>(buf.size()), &read) != FALSE, "Download interrupted");
        if (!read) break;
        total += read; Require(total <= limit, "Download exceeds declared size.");
        if (output.empty()) result.insert(result.end(), buf.begin(), buf.begin() + read);
        else {
            file.write(reinterpret_cast<char*>(buf.data()), read); Require(!!file, "Cannot write download (disk full?).");
            Status(o, L"Đang tải bản cập nhật… " + std::to_wstring(total / 1024) + L" KB", static_cast<int>(total * 100 / limit));
        }
    }
    if (file.is_open()) { file.flush(); Require(!!file, "Cannot flush download."); }
    return result;
}
void CheckPe(const fs::path& exe) {
    std::ifstream f(exe, std::ios::binary); IMAGE_DOS_HEADER dos{}; f.read(reinterpret_cast<char*>(&dos), sizeof(dos));
    Require(!!f && dos.e_magic == IMAGE_DOS_SIGNATURE && dos.e_lfanew >= sizeof(dos) && dos.e_lfanew < 1024 * 1024, "Invalid Manager executable.");
    f.seekg(dos.e_lfanew); DWORD sig{}; IMAGE_FILE_HEADER header{};
    f.read(reinterpret_cast<char*>(&sig), sizeof(sig)); f.read(reinterpret_cast<char*>(&header), sizeof(header));
    Require(!!f && sig == IMAGE_NT_SIGNATURE && header.Machine == IMAGE_FILE_MACHINE_AMD64 && !(header.Characteristics & IMAGE_FILE_DLL), "Manager must be a Windows x64 executable.");
}
Manifest Check(const Options& o, const fs::path& dir) {
    auto raw = Read(dir / L"release.manifest", 8192);
    Verify(raw, Read(dir / L"release.sig", 1024), o.publicKey);
    auto m = Parse(raw);
    auto exe = dir / L"BatHoangManager.exe";
    Require(fs::file_size(exe) == m.size && FileHash(exe) == m.sha256, "Manager size/hash mismatch.");
    CheckPe(exe); return m;
}
fs::path VersionDir(const Options& o, const std::string& v) { Version(v); return o.cache / L"versions" / Wide(v); }
void RemoveStage(const fs::path& stage) {
    if (!fs::exists(stage)) return;
    auto attr = GetFileAttributesW(stage.c_str());
    Require(attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_REPARSE_POINT), "Staging directory must not be a link.");
    for (auto name : {L"BatHoangManager.exe", L"release.manifest", L"release.sig"}) fs::remove(stage / name);
    fs::remove(stage); // Refuse unexpected contents; never recursively delete other files.
}
void AtomicText(const fs::path& path, const std::string& text) {
    auto tmp = path; tmp += L".tmp";
    Write(tmp, Bytes(text.begin(), text.end()));
    Win(MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE, "Cannot commit update state");
}
std::string Current(const Options& o) {
    try {
        auto b = Read(o.cache / L"current.txt", 64); std::string v(b.begin(), b.end());
        auto m = Check(o, VersionDir(o, v)); Require(m.version == v, "Installed version mismatch."); return v;
    } catch (...) { return {}; }
}
void Install(const Options& o, const Bytes& raw, const Bytes& sig, const fs::path& localExe = {}) {
    Verify(raw, sig, o.publicKey); auto m = Parse(raw); Crack(m.url, o.allowLoopback);
    auto final = VersionDir(o, m.version);
    if (fs::exists(final)) { Require(Check(o, final).sha256 == m.sha256, "Version already exists with different contents. Publish a new version."); return; }
    auto stage = o.cache / L"staging";
    RemoveStage(stage);
    fs::create_directory(stage);
    try {
        if (localExe.empty()) Fetch(o, m.url, m.size, stage / L"BatHoangManager.exe");
        else fs::copy_file(localExe, stage / L"BatHoangManager.exe");
        Write(stage / L"release.manifest", raw); Write(stage / L"release.sig", sig);
        Status(o, L"Đang xác minh chữ ký và tệp cập nhật…"); Check(o, stage);
        fs::create_directories(final.parent_path());
        Win(MoveFileExW(stage.c_str(), final.c_str(), MOVEFILE_WRITE_THROUGH) != FALSE, "Cannot install update");
    } catch (...) { try { RemoveStage(stage); } catch (...) {} throw; }
}
bool Running(const Options& o) {
    Handle lock{CreateFileW((o.data / L"manager.lock").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (lock.h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if (e == ERROR_SHARING_VIOLATION) return true;
        Require(e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND, "Cannot inspect Manager data lock.");
    }
    return false;
}
DWORD LaunchExe(const Options& o, const fs::path& exe) {
    Cancel(o);
    auto eventName = L"Local\\BhlUpdateReady-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
    Handle ready{CreateEventW(nullptr, TRUE, FALSE, eventName.c_str())}; Win(ready.h != nullptr, "Cannot create startup event");
    std::wstring command = Quote(exe.wstring()) + L" --update-ready-event " + Quote(eventName) + L" --data-dir " + Quote(o.data.wstring());
    for (const auto& arg : o.arguments) command += L" " + Quote(arg);
    STARTUPINFOW si{sizeof(si)}; PROCESS_INFORMATION pi{};
    Win(CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, exe.parent_path().c_str(), &si, &pi) != FALSE, "Cannot start Manager");
    Handle process{pi.hProcess}, thread{pi.hThread};
    HANDLE waits[]{ready.h, process.h};
    auto start = GetTickCount64();
    for (;;) {
        DWORD w = WaitForMultipleObjects(2, waits, FALSE, 100);
        if (w == WAIT_OBJECT_0) return pi.dwProcessId;
        if (w == WAIT_OBJECT_0 + 1) throw std::runtime_error("Manager exited before startup completed.");
        Win(w != WAIT_FAILED, "Startup wait failed");
        if ((o.cancel && *o.cancel) || GetTickCount64() - start > o.readyTimeout) {
            // Close only the process just created; never terminate pre-existing games.
            EnumWindows([](HWND w, LPARAM p) -> BOOL { DWORD pid{}; GetWindowThreadProcessId(w, &pid); if (pid == static_cast<DWORD>(p)) PostMessageW(w, WM_CLOSE, 0, 0); return TRUE; }, pi.dwProcessId);
            // A hung new process is left alone. Retrying another version could overlap its data lock.
            throw StartupUncertain("Manager did not acknowledge startup. Close that window and retry.");
        }
    }
}
DWORD Launch(const Options& o, const std::string& version) { return LaunchExe(o, VersionDir(o, version) / L"BatHoangManager.exe"); }
std::string Feed(const Options& o) {
    if (!o.feed.empty()) {
        Require(!o.feed.ends_with('/'), "Invalid update feed.");
        Crack(o.feed, o.allowLoopback); return o.feed;
    }
    auto b = Read(o.source / L"updater.ini", 8192); std::string s(b.begin(), b.end());
    std::istringstream in(s); std::string line, feed;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        Require(line.starts_with("feed=") && feed.empty(), "Invalid updater.ini."); feed = line.substr(5);
    }
    Require(!feed.empty() && !feed.ends_with('/'), "Missing update feed."); Crack(feed, o.allowLoopback); return feed;
}
}
Bytes Read(const fs::path& path, size_t limit) {
    std::ifstream in(path, std::ios::binary); Require(!!in, "Required update file is missing.");
    auto n = fs::file_size(path); Require(n > 0 && n <= limit, "Invalid update file size.");
    Bytes b(static_cast<size_t>(n)); in.read(reinterpret_cast<char*>(b.data()), static_cast<std::streamsize>(n));
    Require(!!in, "Cannot read update file."); return b;
}
void Write(const fs::path& path, const Bytes& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc); Require(!!out, "Cannot create update file.");
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())); out.flush(); Require(!!out, "Cannot write update file.");
}
std::string Hash(const Bytes& bytes) { Digest d; d.Add(bytes.data(), bytes.size()); return Hex(d.Finish()); }
std::string FileHash(const fs::path& path) {
    std::ifstream in(path, std::ios::binary); Require(!!in, "Cannot open Manager executable."); Digest d; std::array<unsigned char, 65536> b{};
    while (in) { in.read(reinterpret_cast<char*>(b.data()), b.size()); if (in.gcount()) d.Add(b.data(), static_cast<size_t>(in.gcount())); }
    Require(in.eof(), "Cannot read Manager executable."); return Hex(d.Finish());
}
void Verify(const Bytes& raw, const Bytes& signature, const Bytes& publicKey) {
    Require(!raw.empty() && raw.size() <= 8192 && signature.size() == 384 && publicKey.size() <= 1024, "Invalid signature envelope.");
    Alg alg(BCRYPT_RSA_ALGORITHM); BCRYPT_KEY_HANDLE key{};
    Require(BCryptImportKeyPair(alg.h, nullptr, BCRYPT_RSAPUBLIC_BLOB, &key, const_cast<PUCHAR>(publicKey.data()), static_cast<ULONG>(publicKey.size()), 0) >= 0, "Invalid update public key.");
    Digest d; d.Add(raw.data(), raw.size()); auto hash = d.Finish();
    BCRYPT_PKCS1_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM};
    auto status = BCryptVerifySignature(key, &padding, hash.data(), static_cast<ULONG>(hash.size()), const_cast<PUCHAR>(signature.data()), static_cast<ULONG>(signature.size()), BCRYPT_PAD_PKCS1);
    BCryptDestroyKey(key); Require(status >= 0, "Update signature is invalid.");
}
Manifest Parse(const Bytes& bytes) {
    Require(!bytes.empty() && bytes.size() <= 8192, "Invalid manifest size.");
    std::string raw(bytes.begin(), bytes.end());
    Require(std::all_of(raw.begin(), raw.end(), [](unsigned char c) { return c == '\n' || (c >= 32 && c <= 126); }) && raw.ends_with('\n'), "Invalid manifest encoding.");
    std::istringstream in(raw); std::string line;
    auto field = [&](const char* name) { Require(!!std::getline(in, line) && line.starts_with(name), "Invalid manifest field/order."); return line.substr(strlen(name)); };
    Require(!!std::getline(in, line) && line == "BHL-UPDATES-1", "Unsupported update manifest.");
    Manifest m; m.version = field("version="); Version(m.version); m.url = field("url=");
    auto size = field("size="); Require(!size.empty() && size.size() <= 9 && std::all_of(size.begin(), size.end(), [](char c) { return c >= '0' && c <= '9'; }), "Invalid payload size.");
    m.size = std::stoull(size); Require(m.size >= 1024 && m.size <= MaxApp, "Payload size out of range.");
    m.sha256 = field("sha256="); Require(m.sha256.size() == 64 && std::all_of(m.sha256.begin(), m.sha256.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'); }), "Invalid SHA256.");
    Require(field("minLauncher=") == "1", "Update requires a newer launcher.");
    Require(field("channel=") == "stable" && !std::getline(in, line), "Invalid channel or extra fields."); return m;
}
int Compare(const std::string& a, const std::string& b) { auto x = Version(a), y = Version(b); return x < y ? -1 : x > y ? 1 : 0; }
std::wstring Quote(const std::wstring& s) {
    std::wstring r = L"\""; size_t backslashes{};
    for (auto c : s) { if (c == L'\\') ++backslashes; else { r.append(backslashes * (c == L'\"' ? 2 : 1), L'\\'); if (c == L'\"') r += L'\\'; r += c; backslashes = 0; } }
    r.append(backslashes * 2, L'\\'); return r + L'\"';
}
bool AllowedUrl(const std::string& url, bool loopback) { try { Crack(url, loopback); return true; } catch (...) { return false; } }
Result Inspect(const Options& o, const std::string& currentVersion) {
    Version(currentVersion);
    Status(o, L"Đang kiểm tra bản cập nhật…");
    auto feed = Feed(o);
    auto raw = Fetch(o, feed + "/release.manifest", 8192);
    auto signature = Fetch(o, feed + "/release.sig", 1024);
    Cancel(o);
    Verify(raw, signature, o.publicKey);
    auto latest = Parse(raw); Crack(latest.url, o.allowLoopback);
    int order = Compare(latest.version, currentVersion);
    Result r; r.version = latest.version;
    r.outcome = order > 0 ? "available" : order == 0 ? "up-to-date" : "ahead";
    return r; // Read-only: never install, launch, stop sessions or change current.txt.
}
Bytes EmbeddedKey() {
    auto module=GetModuleHandleW(nullptr);auto resource=FindResourceW(module,MAKEINTRESOURCEW(201),RT_RCDATA);
    auto loaded=resource?LoadResource(module,resource):nullptr;
    auto key=loaded?static_cast<const unsigned char*>(LockResource(loaded)):nullptr;
    Require(key!=nullptr,"Update public key is missing.");return Bytes(key,key+SizeofResource(module,resource));
}
fs::path DefaultCache() {
    PWSTR local{};Require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local)),"Cannot find LocalAppData.");
    fs::path result=fs::path(local)/L"BatHoangManagerUpdates";CoTaskMemFree(local);return result;
}
Result Stage(const Options& o,const std::string& currentVersion) {
    Version(currentVersion);Require(o.cache.is_absolute(),"Update cache must be absolute.");
    Status(o,L"Đang kiểm tra bản cập nhật…");
    auto feed=Feed(o);auto raw=Fetch(o,feed+"/release.manifest",8192);auto sig=Fetch(o,feed+"/release.sig",1024);
    Verify(raw,sig,o.publicKey);auto latest=Parse(raw);Crack(latest.url,o.allowLoopback);
    auto order=Compare(latest.version,currentVersion);Result r;r.version=latest.version;
    if(order<=0){r.outcome=order==0?"up-to-date":"ahead";return r;}
    Cancel(o);fs::create_directories(o.cache);
    Handle lock{CreateFileW((o.cache/L"updater.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
    Win(lock.h!=INVALID_HANDLE_VALUE,"Another updater is already running");
    std::string blocked;
    try{auto bytes=Read(o.cache/L"blocked.txt",64);blocked.assign(bytes.begin(),bytes.end());}catch(const std::exception&){}
    Require(blocked!=latest.version,"This release previously failed startup. Wait for a newer release.");
    Install(o,raw,sig);Cancel(o);r.outcome="staged";return r;
}
Result StageLocal(const Options& o,const fs::path& package) {
    Require(o.cache.is_absolute(),"Update cache must be absolute.");fs::create_directories(o.cache);
    Handle lock{CreateFileW((o.cache/L"updater.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
    Win(lock.h!=INVALID_HANDLE_VALUE,"Another updater is already running");
    auto raw=Read(package/L"release.manifest",8192);auto sig=Read(package/L"release.sig",1024);
    Install(o,raw,sig,package/L"BatHoangManager.exe");Result r;r.version=Parse(raw).version;r.outcome="staged";return r;
}
namespace {
fs::path Self() {
    std::wstring s(32768,L'\0');auto n=GetModuleFileNameW(nullptr,s.data(),static_cast<DWORD>(s.size()));
    Win(n>0&&n<s.size(),"Cannot locate Manager executable");s.resize(n);return fs::path(s);
}
DWORD Pid(const std::wstring& s) {
    Require(!s.empty()&&s.size()<=10&&std::all_of(s.begin(),s.end(),[](wchar_t c){return c>=L'0'&&c<=L'9';}),"Invalid process ID.");
    auto n=std::stoull(s);Require(n>0&&n<=MAXDWORD,"Invalid process ID.");return static_cast<DWORD>(n);
}
}
void BeginRestart(const Options& o,const std::string& version,const std::vector<DWORD>& children) {
    Require(o.cache.is_absolute()&&o.data.is_absolute(),"Restart paths must be absolute.");
    auto target=Check(o,VersionDir(o,version));Require(target.version==version,"Staged version mismatch.");
    auto suffix=std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    auto readyName=L"Local\\BhlRestartReady-"+suffix,goName=L"Local\\BhlRestartGo-"+suffix;
    Handle ready{CreateEventW(nullptr,TRUE,FALSE,readyName.c_str())},go{CreateEventW(nullptr,TRUE,FALSE,goName.c_str())};
    Win(ready.h&&go.h,"Cannot create restart handshake");auto exe=Self();
    std::wstring cmd=Quote(exe.wstring())+L" --finish-update "+Quote(Wide(version))+L" --restart-cache "+Quote(o.cache.wstring())
        +L" --restart-data "+Quote(o.data.wstring())+L" --restart-parent "+std::to_wstring(GetCurrentProcessId())
        +L" --restart-ready "+Quote(readyName)+L" --restart-go "+Quote(goName);
    for(auto pid:children)cmd+=L" --restart-child "+std::to_wstring(pid);
    for(const auto& arg:o.arguments)cmd+=L" --restart-arg "+Quote(arg);
    Require(cmd.size()<32767,"Too many open cards to restart automatically.");
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
    Win(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,exe.parent_path().c_str(),&si,&pi)!=FALSE,"Cannot start update helper");
    Handle process{pi.hProcess},thread{pi.hThread};HANDLE waits[]{ready.h,process.h};
    Require(WaitForMultipleObjects(2,waits,FALSE,5000)==WAIT_OBJECT_0,"Update helper was not ready. Manager was left open.");
    Win(SetEvent(go.h)!=FALSE,"Cannot commit restart");
}
int FinishRestart(int argc,wchar_t** argv) {
    Options o;o.publicKey=EmbeddedKey();std::string version;DWORD parentId{};std::vector<DWORD> childIds;
    std::wstring readyName,goName;
    for(int i=1;i<argc;++i){
        std::wstring flag=argv[i];Require(i+1<argc,"Incomplete restart command.");std::wstring value=argv[++i];
        if(flag==L"--finish-update"){Require(std::all_of(value.begin(),value.end(),[](wchar_t c){return c<128;}),"Invalid version.");for(auto c:value)version+=static_cast<char>(c);}
        else if(flag==L"--restart-cache")o.cache=value;
        else if(flag==L"--restart-data")o.data=value;
        else if(flag==L"--restart-parent")parentId=Pid(value);
        else if(flag==L"--restart-child")childIds.push_back(Pid(value));
        else if(flag==L"--restart-ready")readyName=value;
        else if(flag==L"--restart-go")goName=value;
        else if(flag==L"--restart-arg")o.arguments.push_back(value);
        else throw std::runtime_error("Unknown restart option.");
    }
    Require(o.cache.is_absolute()&&o.data.is_absolute()&&parentId&&parentId!=GetCurrentProcessId()&&!readyName.empty()&&!goName.empty(),"Invalid restart configuration.");
    auto exe=Self();auto originalHash=FileHash(exe);
    Handle parent{OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,parentId)};
    Win(parent.h!=nullptr,"Cannot track original Manager");
    std::wstring parentImage(32768,L'\0');DWORD imageSize=static_cast<DWORD>(parentImage.size());
    Win(QueryFullProcessImageNameW(parent.h,0,parentImage.data(),&imageSize)!=FALSE,"Cannot verify original Manager");parentImage.resize(imageSize);
    Require(fs::equivalent(exe,fs::path(parentImage)),"Restart helper must match its parent executable.");
    struct Children {std::vector<HANDLE> handles;~Children(){for(auto h:handles)CloseHandle(h);}} children;
    for(auto pid:childIds){Require(pid!=GetCurrentProcessId()&&pid!=parentId,"Invalid child process.");auto h=OpenProcess(SYNCHRONIZE,FALSE,pid);if(h)children.handles.push_back(h);else Require(GetLastError()==ERROR_INVALID_PARAMETER,"Cannot track a game process.");}
    Handle ready{OpenEventW(EVENT_MODIFY_STATE,FALSE,readyName.c_str())},go{OpenEventW(SYNCHRONIZE,FALSE,goName.c_str())};
    Win(ready.h&&go.h,"Cannot open restart handshake");
    Check(o,VersionDir(o,version));Win(SetEvent(ready.h)!=FALSE,"Cannot acknowledge restart");
    HANDLE waits[]{go.h,parent.h};
    if(WaitForMultipleObjects(2,waits,FALSE,10000)!=WAIT_OBJECT_0)return 2;
    auto until=GetTickCount64()+30000;
    auto wait=[&](HANDLE process){auto now=GetTickCount64();return WaitForSingleObject(process,now>=until?0:static_cast<DWORD>(until-now))==WAIT_OBJECT_0;};
    Require(wait(parent.h),"Manager did not close. Update was not applied.");
    for(auto h:children.handles)Require(wait(h),"A game process did not close. Close it before reopening Manager.");
    Handle lock{CreateFileW((o.cache/L"updater.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
    Win(lock.h!=INVALID_HANDLE_VALUE,"Another updater is already running");
    Require(!Running(o),"Another Manager has opened this data directory. Update was deferred.");
    Result r;r.version=version;r.outcome="updated";
    try{Check(o,VersionDir(o,version));r.pid=Launch(o,version);}
    catch(const StartupUncertain&){throw;}
    catch(const std::exception&){
        Require(!Running(o),"Another Manager is running. Rollback was deferred.");
        Require(FileHash(exe)==originalHash,"Original Manager changed; cannot restore it.");
        AtomicText(o.cache/L"blocked.txt",version);r.outcome="rollback";r.pid=LaunchExe(o,exe);
    }
    if(r.outcome=="updated")AtomicText(o.cache/L"current.txt",version);
    std::ofstream report(o.cache/L"restart-result.json",std::ios::trunc);
    report<<"{\"version\":\""<<r.version<<"\",\"outcome\":\""<<r.outcome<<"\",\"pid\":"<<r.pid<<",\"waitedForGames\":"<<children.handles.size()<<"}\n";
    return 0;
}
Result Run(const Options& o) {
    Require(o.source.is_absolute() && o.cache.is_absolute() && o.data.is_absolute(), "Updater paths must be absolute.");
    fs::create_directories(o.cache);
    Handle lock{CreateFileW((o.cache / L"updater.lock").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    Win(lock.h != INVALID_HANDLE_VALUE, "Another launcher is already checking updates");
    Result r;
    if (Running(o)) {
        if (!o.allowLoopback) if (auto w = FindWindowW(L"BatHoangManagerWindow", nullptr)) { ShowWindow(w, IsIconic(w) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(w); }
        Status(o, L"Manager đang chạy. Giữ nguyên các phiên; kiểm tra cập nhật ở lần mở sau.", 100);
        r.outcome = "already-running"; return r;
    }
    Status(o, L"Đang kiểm tra bản cập nhật…");
    auto current = Current(o);
    auto bundledVersion = current;
    // Signed bundled version is also the first-install/offline recovery source.
    try {
        auto bundled = Check(o, o.source / L"bundled");
        if (current.empty() || Compare(bundled.version, current) > 0) {
            Install(o, Read(o.source / L"bundled/release.manifest", 8192), Read(o.source / L"bundled/release.sig", 1024), o.source / L"bundled/BatHoangManager.exe");
            bundledVersion = bundled.version;
            if (current.empty()) { current = bundled.version; AtomicText(o.cache / L"current.txt", current); }
        }
    } catch (const std::exception& e) { r.warning = e.what(); }
    auto selected = bundledVersion;
    try {
        auto feed = Feed(o);
        auto raw = Fetch(o, feed + "/release.manifest", 8192);
        auto sig = Fetch(o, feed + "/release.sig", 1024);
        Verify(raw, sig, o.publicKey); auto latest = Parse(raw);
        if (selected.empty() || Compare(latest.version, selected) > 0) {
            Install(o, raw, sig); selected = latest.version;
        }
        r.warning.clear();
    } catch (const std::exception& e) { Cancel(o); r.warning = e.what(); }
    Require(!selected.empty(), ("No verified Manager is available. " + r.warning).c_str());
    // A previous startup failure quarantines that exact release, until the publisher uses a newer version.
    std::string blocked;
    try { auto b = Read(o.cache / L"blocked.txt", 64); blocked.assign(b.begin(), b.end()); } catch (...) {}
    if (selected == blocked && selected != current && !current.empty()) { selected = current; r.warning = "Latest version failed startup previously; keeping the last working version."; }
    Check(o, VersionDir(o, selected));
    Status(o, r.warning.empty() ? L"Đang mở Manager " + Wide(selected) + L"…" : L"Chưa cập nhật được. Đang mở bản đã xác minh " + Wide(selected) + L"…", 100);
    try { r.pid = Launch(o, selected); }
    catch (const StartupUncertain&) { throw; }
    catch (...) {
        Cancel(o);
        if (selected == current || current.empty() || Running(o)) throw;
        AtomicText(o.cache / L"blocked.txt", selected);
        r.warning = "New version failed startup; restored previous version.";
        selected = current; Check(o, VersionDir(o, current)); r.pid = Launch(o, current);
    }
    AtomicText(o.cache / L"current.txt", selected);
    r.version = selected; r.outcome = !r.warning.empty() ? "fallback" : selected == current ? "current" : "updated";
    return r;
}
}
