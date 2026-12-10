#include "../src/core.h"
#include "../src/boss_schedule.h"
#include "../src/ocr.h"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <stdexcept>
#include <shellapi.h>

void Check(bool result, const char* message) { if (!result) throw std::runtime_error(message); }
template<class F> void MustThrow(F action) { bool threw = false; try { action(); } catch (...) { threw = true; } Check(threw, "Expected rejection."); }
int wmain(int argc, wchar_t** argv) {
    try {
        Check(argc == 2 || (argc == 4 && wcscmp(argv[2],L"--ocr-image") == 0), "Usage: ManagerTests.exe TEST_WORKSPACE [--ocr-image CHARACTER_SELECTION.png]");
        auto root = std::filesystem::absolute(argv[1]) / (L"manager-test-" + std::to_wstring(GetCurrentProcessId()));
        Check(!std::filesystem::exists(root), "Test directory already exists; choose another workspace.");
        std::filesystem::create_directories(root);
        std::vector<bhl::Account> expected{{L"formcheck_one", L"", L"Mật_khẩu_123!"}, {L"formcheck_two", L"test@example.org", L"quote_\"\\<&_123"}};
        Check(bhl::Validate(expected[0]).empty(), "Valid account rejected.");
        Check(!bhl::Validate({L"bad name",L"",L"short"}).empty(), "Invalid account accepted.");
        std::cout << "PASS validation\n";
        auto plain = bhl::Encode(expected);
        auto decoded = bhl::Decode(plain);
        Check(decoded.size() == expected.size() && decoded[0].password == expected[0].password && decoded[1].email == expected[1].email, "Serialization mismatch.");
        for (size_t i = 0; i < plain.size(); ++i) {
            std::vector<unsigned char> truncated(plain.begin(), plain.begin() + i);
            MustThrow([&] { bhl::Decode(truncated); });
        }
        auto extra = plain; extra.push_back(1); MustThrow([&] { bhl::Decode(extra); });
        auto badCount = plain; badCount[4] = 255; badCount[5] = 255; MustThrow([&] { bhl::Decode(badCount); });
        std::cout << "PASS serialization and malformed vault rejection\n";
        auto encrypted = bhl::Protect(plain);
        Check(encrypted != plain && bhl::Unprotect(encrypted) == plain, "DPAPI roundtrip failed.");
        encrypted.back() ^= 1; MustThrow([&] { bhl::Unprotect(encrypted); });
        std::cout << "PASS Windows user DPAPI and tamper rejection\n";
        auto file = root / L"accounts.bin";
        bhl::Save(file, expected);
        auto loaded = bhl::Load(file);
        Check(loaded.size() == 2 && loaded[1].password == expected[1].password, "Saved vault mismatch.");
        expected.erase(expected.begin()); bhl::Save(file, expected);
        Check(bhl::Load(file).size() == 1, "Atomic replacement failed.");
        Check(!std::filesystem::exists(root / L"accounts.bin.tmp"), "Temporary file leaked.");
        std::ifstream stream(file, std::ios::binary);
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(stream)), {});
        std::wstring secret = expected[0].password;
        auto first = reinterpret_cast<const unsigned char*>(secret.data());
        Check(std::search(bytes.begin(),bytes.end(),first,first + secret.size()*2) == bytes.end(), "Plain password in saved file.");
        std::cout << "PASS atomic encrypted file save/load\n";
        std::wstring special = L"\"\\</script>\r\n\tKiểm thử\u2028";
        Check(bhl::JsonStringValue(bhl::JsString(special)) == special, "JS literal escaping mismatch.");
        Check(bhl::JsString(L"\"").find(L"\\u0022") != std::wstring::npos, "Quote not escaped.");
        std::cout << "PASS script argument and response escaping\n";
        std::ofstream corrupt(root / L"bad.bin",std::ios::binary); corrupt << "bad"; corrupt.close();
        MustThrow([&] { bhl::Load(root / L"bad.bin"); });
        Check(bhl::Load(file).size() == 1, "Unrelated good vault changed.");
        std::cout << "PASS corrupt file rejection without replacing good data\n";
        Check(bhl::MatchesResumeAccount(L"Vào lại tài khoản bathoangzxc001",L"bathoangzxc001"),"Vietnamese resume label not recognized.");
        Check(bhl::MatchesResumeAccount(L"Vao lai tai khoan bathoangzxc001",L"bathoangzxc001"),"Unaccented resume label not recognized.");
        Check(!bhl::MatchesResumeAccount(L"Vào lại tài khoản bathoangzxc0012",L"bathoangzxc001"),"Wrong account suffix accepted.");
        Check(!bhl::MatchesResumeAccount(L"Vào lại tài khoản someone_else",L"bathoangzxc001"),"Different account accepted.");
        Check(!bhl::MatchesResumeAccount(L"Đăng ký bathoangzxc001",L"bathoangzxc001"),"Registration label treated as resume.");
        std::cout << "PASS exact resume label/account matching\n";
        Check(bhl::MatchesCharacterSelection({L"Chọn nhân vật",L"Đăng xuất",L"Vào game"}),"Character selection not recognized.");
        Check(bhl::MatchesCharacterSelection({L"Chon nhan vat",L"Dang xuat",L"Vao game"}),"Unaccented character selection not recognized.");
        Check(bhl::MatchesCharacterSelection({L"Chon nhän vat'",L"Våo game"}),"Observed OCR output not recognized.");
        Check(!bhl::MatchesCharacterSelection({L"Chọn nhân vật"}),"Incomplete character selection accepted.");
        Check(!bhl::MatchesCharacterSelection({L"Đăng nhập",L"Đăng xuất",L"Vào game"}),"Login screen accepted as character selection.");
        std::cout << "PASS positive character-selection screen matching\n";
        Check(bhl::GameDataFolder(root,L"FormCheck_ONE") == bhl::GameDataFolder(root,L"formcheck_one"),"Account profile casing changed.");
        Check(bhl::GameDataFolder(root,L"formcheck_one") != bhl::GameDataFolder(root,L"formcheck_two"),"Accounts share a game data folder.");
        Check(bhl::GameWindowClass(root,L"FORMCHECK_ONE") == bhl::GameWindowClass(root,L"formcheck_one"),"Window key casing mismatch.");
        Check(bhl::GameWindowClass(root,L"formcheck_one") != bhl::GameWindowClass(root,L"formcheck_two"),"Accounts share a window identity.");
        Check(bhl::GameWindowClass(root,L"formcheck_one") != bhl::GameWindowClass(root/L"other",L"formcheck_one"),"Separate vaults share a window identity.");
        MustThrow([&] { bhl::GameDataFolder(root,L"../other"); });
        std::cout << "PASS stable per-account profile and window identity\n";
        for (const std::wstring value : {L"",L"normal",L"C:\\folder with spaces\\",L"a\"b\\",L"a&b"}) {
            auto command = L"app.exe " + bhl::QuoteArgument(value);
            int count{}; auto args = CommandLineToArgvW(command.c_str(),&count);
            Check(args && count == 2 && value == args[1],"Windows command argument quoting failed.");
            LocalFree(args);
        }
        std::cout << "PASS Windows process argument quoting\n";
        bhl::BossSchedule schedule;
        for(unsigned area=1;area<=50;++area){
            const auto bit=std::uint64_t{1}<<(area-1);
            Check(bhl::NonVipBossShards(bit)==(area>=31&&area<=40?0:bit),"Incorrect VIP shard boundary.");
        }
        constexpr auto snake=*bhl::FindBoss(2,952);
        Check(bhl::FindBoss(8,952)&&!bhl::FindBoss(8,963),"Secondary location or map filter incorrect.");
        Check(bhl::FindBoss(15,964)&&bhl::FindBoss(9,1252)&&bhl::FindBoss(2,1062),"Missing named destination.");
        for(const auto& boss:bhl::bossCatalog){
            Check(boss.type>3&&boss.type<4096&&boss.maps.size()>0,"Boss cannot be addressed.");
            for(int map:boss.maps)Check(bhl::FindBoss(map,boss.type)==&boss,"Ambiguous boss destination.");
        }
        constexpr unsigned start=7*3600; // 14:00 in UTC+7
        Check(schedule.Observe(snake,1,start-600,1000)==0,"Pre-wave skull triggered.");
        Check(schedule.Observe(snake,1,start-1,600000)==0,"Baseline changed after observation gap.");
        Check(schedule.Observe(snake,1,start,601000)==0,"Old skull attributed to new wave.");
        Check(schedule.Observe(snake,9,start+1,602000)==8,"New shard was not selected.");
        Check(schedule.Observe(snake,25,start+2,603000)==24,"Multiple new shards lost.");
        Check(schedule.Observe(snake,1,start+3,604000)==0,"Vanished skull retained.");
        Check(!bhl::BossWindow(*bhl::FindBoss(2,950),start),"Wrong boss schedule.");
        Check(schedule.Observe(snake,33,start+61,662000)==0,"Stale observation treated as a new skull.");
        Check(schedule.Observe(snake,41,start+62,663000)==8,"Fresh in-hour skull was missed.");
        std::cout << "PASS boss schedule and pre-existing shard exclusion\n11/11 native checks passed\n";
        if (argc == 4) {
            std::ifstream image(std::filesystem::path(argv[3]),std::ios::binary);
            Check(image.good(),"Cannot open OCR image fixture.");
            std::vector<unsigned char> png((std::istreambuf_iterator<char>(image)),{});
            auto screen = bhl::FindResumeButton(std::move(png),L"formcheck_user");
            if (!screen.characterSelection) {
                std::cerr << "OCR normalized text: ";
                for (wchar_t c : bhl::NormalizeUiText(screen.observations)) std::cerr.put(static_cast<char>(c));
                std::cerr << "\nOCR engine error: " << (screen.error.empty() ? "no" : "yes") << '\n';
            }
            Check(screen.error.empty() && screen.characterSelection,"Windows OCR did not recognize captured character selection.");
            std::cout << "PASS Windows OCR on captured character-selection screen\n";
        }
        return 0;
    } catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
