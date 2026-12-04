#include "../src/updater.h"
#include <shellapi.h>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
unsigned passed{};
void Check(bool ok) { if (!ok) throw std::runtime_error("Assertion failed."); ++passed; }
template<class F> void Reject(F f) { bool rejected = false; try { f(); } catch (...) { rejected = true; } Check(rejected); }
std::string Json(const std::string& s) {
    std::string r = "\"";
    for (unsigned char c : s) { if (c == '"' || c == '\\') r += '\\'; if (c < 32) r += ' '; else r += static_cast<char>(c); }
    return r + '"';
}
std::string Valid(const std::string& v = "1.11.0") { return "BHL-UPDATES-1\nversion=" + v + "\nurl=https://example.com/app.exe\nsize=4096\nsha256=" + std::string(64, 'A') + "\nminLauncher=1\nchannel=stable\n"; }
update::Manifest Parse(const std::string& s) { return update::Parse(update::Bytes(s.begin(), s.end())); }
}
int wmain(int argc, wchar_t** argv) {
    if(argc>1&&std::wstring(argv[1])==L"--finish-update"){try{return update::FinishRestart(argc,argv);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
    if(argc>=7&&std::wstring(argv[1])==L"stage"){
        update::Options o;o.source=argv[2];o.cache=argv[3];o.publicKey=update::Read(argv[5],1024);o.allowLoopback=true;
        std::wstring v=argv[4];std::string version;for(auto c:v)version+=static_cast<char>(c);
        std::atomic_bool cancel=argc>7&&std::wstring(argv[7])==L"--cancel";o.cancel=&cancel;
        try{auto r=update::Stage(o,version);std::ofstream(argv[6])<<"{\"version\":"<<Json(r.version)<<",\"outcome\":"<<Json(r.outcome)<<'}';return 0;}
        catch(const std::exception& e){std::ofstream(argv[6])<<"{\"error\":"<<Json(e.what())<<'}';return 1;}
    }
    if (argc >= 6 && std::wstring(argv[1]) == L"inspect") {
        update::Options o; o.source=argv[2];o.publicKey=update::Read(argv[4],1024);o.allowLoopback=true;
        std::wstring version(argv[3]);std::atomic_bool cancel=argc>6&&std::wstring(argv[6])==L"--cancel";o.cancel=&cancel;
        try {
            std::string ascii;for(auto c:version)ascii+=static_cast<char>(c);
            auto r=update::Inspect(o,ascii);
            std::ofstream f(argv[5]);f<<"{\"version\":"<<Json(r.version)<<",\"outcome\":"<<Json(r.outcome)<<",\"pid\":"<<r.pid<<'}';return 0;
        }catch(const std::exception& e){std::ofstream f(argv[5]);f<<"{\"error\":"<<Json(e.what())<<'}';return 1;}
    }
    if (argc == 4 && std::wstring(argv[1]) == L"verify") {
        try {
            update::fs::path dir(argv[2]);
            auto raw = update::Read(dir / L"release.manifest", 8192);
            update::Verify(raw, update::Read(dir / L"release.sig", 1024), update::Read(argv[3], 1024));
            auto m = update::Parse(raw); auto exe = dir / L"BatHoangManager.exe";
            Check(update::fs::file_size(exe) == m.size && update::FileHash(exe) == m.sha256);
            std::cout << "Verified signed release: " << m.version << '\n'; return 0;
        } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    }
    if (argc >= 7 && std::wstring(argv[1]) == L"run") {
        update::Options o; o.source = argv[2]; o.cache = argv[3]; o.data = argv[4];
        o.publicKey = update::Read(argv[5], 1024); o.allowLoopback = true; o.readyTimeout = 2000;
        for (int i = 7; i < argc; ++i) o.arguments.emplace_back(argv[i]);
        try {
            auto r = update::Run(o);
            std::ofstream f(argv[6]); f << "{\"version\":" << Json(r.version) << ",\"outcome\":" << Json(r.outcome) << ",\"warning\":" << Json(r.warning) << ",\"pid\":" << r.pid << '}';
            return 0;
        } catch (const std::exception& e) {
            std::ofstream f(argv[6]); f << "{\"error\":" << Json(e.what()) << '}'; return 1;
        }
    }
    try {
        Check(update::Hash({'a','b','c'}) == "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD");
        Check(Parse(Valid()).version == "1.11.0");
        Check(update::Compare("1.11.0", "1.9.99") > 0);
        Check(update::Compare("2.0.0", "2.0.0") == 0);
        for (auto v : {"../x", "1.2", "01.2.3", "1.2.3.4", "1.2.-1", "10000.1.1", "1.2.3/evil"}) Reject([&] { Parse(Valid(v)); });
        for (auto tail : {"extra\n", "\r", "channel=beta\n"}) Reject([&] { Parse(Valid() + tail); });
        auto bad = Valid(); bad.replace(bad.find("size=4096"), 9, "size=0"); Reject([&] { Parse(bad); });
        bad = Valid(); bad.replace(bad.find("minLauncher=1"), 13, "minLauncher=2"); Reject([&] { Parse(bad); });
        Check(update::AllowedUrl("https://github.com/a/b/releases/latest/download", false));
        Check(!update::AllowedUrl("http://example.com/app.exe", false));
        Check(!update::AllowedUrl("http://127.0.0.1/app.exe", false));
        Check(update::AllowedUrl("http://127.0.0.1:8000/app.exe", true));
        for (auto url : {"http://localhost/a", "http://127.0.0.1.evil/a", "https://u:p@example.com/a", "file:///a", "https://example.com/a#frag", "https://example.com/\r\n"}) Check(!update::AllowedUrl(url, true));
        for (const std::wstring s : {L"", L"simple", L"a b", L"a\"b", L"C:\\path with spaces\\", L"a\\\\\" b"}) {
            auto cmd = L"app " + update::Quote(s); int n{}; auto args = CommandLineToArgvW(cmd.c_str(), &n);
            Check(args && n == 2 && s == args[1]); LocalFree(args);
        }
        Reject([] { update::Verify({'x'}, update::Bytes(384), {}); });
        std::cout << "Updater unit checks passed: " << passed << '\n'; return 0;
    } catch (const std::exception& e) { std::cerr << "Updater test failed after " << passed << ": " << e.what() << '\n'; return 1; }
}
