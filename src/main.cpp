#include "core.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <map>

#include "boss_schedule.h"
#include <chrono>
#include "ocr.h"
#include "area.h"
#include "area_ocr_config.h"
#include "app_version.h"
#include "updater.h"
#include <functional>
#include <objbase.h>
#include <objidl.h>
#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>
#include <wrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>
#include <bit>
#include <fstream>
#include <future>
#include <deque>
#include <memory>
#include <optional>
#include <stdexcept>
#include <cmath>
#include <mutex>

using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Callback;
namespace fs = std::filesystem;

enum : int { Name = 100, Email, Password, Confirm, SaveCard, NewCard, Cards, DeleteCard, OpenRegister, OpenGame, EditCard, HidePanel, AccountsView, GamesView, GridView, AreaInput, AreaApply, AreaCancel, EcoMode, InventoryView, CheckUpdates, MapSelect, TravelApply, MapAdd, MapEdit, MapDelete, BossToggle, BossMap, BossName, BossPathToggle };
constexpr UINT BossModeMessage=WM_APP+59, BossNoticeMessage=WM_APP+60, BossCapabilityMessage=WM_APP+61, BossTargetMessage=WM_APP+62;
constexpr UINT TravelRequestMessage=WM_APP+57, TravelReplyMessage=WM_APP+58;
constexpr UINT GameReadyMessage = WM_APP + 41;
constexpr UINT FixtureTickMessage = WM_APP + 42;
constexpr UINT GameFocusMessage = WM_APP + 43;
constexpr UINT EcoRateMessage=WM_APP+56;
constexpr UINT GameVisibilityMessage = WM_APP + 44;
constexpr UINT AreaRequestMessage=WM_APP+45, AreaCancelMessage=WM_APP+46, AreaReplyMessage=WM_APP+47, AreaCapabilityMessage=WM_APP+48;
constexpr UINT FixtureBlockMessage=WM_APP+49, FixtureAreaMessage=WM_APP+50;
constexpr UINT EcoModeMessage=WM_APP+51, EcoCapabilityMessage=WM_APP+52;
constexpr UINT InventoryChangedMessage=WM_APP+63, BossPathModeMessage=WM_APP+64;
constexpr UINT InventoryReadMessage=WM_APP+53, InventoryCapabilityMessage=WM_APP+54, InventoryFixtureDeltaMessage=WM_APP+55;
constexpr wchar_t GameHostClass[] = L"BhlGameHostPanel";
LRESULT CALLBACK CardListProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

struct App {
    HWND window{}, name{}, email{}, password{}, confirm{}, save{}, fresh{}, cards{}, remove{}, open{}, game{}, status{};
    HWND title{}, subtitle{}, nameLabel{}, emailLabel{}, passLabel{}, confirmLabel{}, cardsLabel{}, webTitle{}, webHint{};
    HWND edit{}, dismiss{}, editorTitle{};
    HWND accountsTab{}, gamesTab{}, gridButton{}, areaLabel{}, areaInput{}, areaApply{};
    HWND mapSelect{},mapInput{},mapAdd{},mapEdit{},mapDelete{},mapListLabel{},travelButton{};
    unsigned travelArea=0,travelToken=0;
    ULONGLONG travelStarted=0;
    bool travelWaiting=false;
    std::wstring travelName,lastTravelStatus;
    HWND versionLabel{}, checkUpdates{};
    struct UpdateWork { std::atomic_bool cancelled{}; std::mutex mutex; std::wstring progress; };
    std::shared_ptr<UpdateWork> updateWork;
    std::future<update::Result> updateFuture;
    fs::path updateSmokeReport;
    bool updateDisabledObserved=false;
    fs::path restartSmokeReport,restartPackage,restartCache;
    bool restartResumed=false,restartSmokeTriggered=false;
    unsigned inventoryWatch=5611;
    fs::path inventorySmokeReport;bool inventoryFixture=false;unsigned inventorySmokeStage=0;ULONGLONG inventorySmokeStarted=0;bool inventorySmokePending=false;
    HWND inventoryButton{};bool inventoryVisible=false;EventRegistrationToken inventoryMessage{};
    HWND ecoSelect{};unsigned ecoMode=15;bool ecoExplicit=false,ecoMemorySupported=false,ecoMemoryLow=false,ecoReportPending=false;
    fs::path ecoReportDir;EventRegistrationToken ecoMessage{};
    bool softwareRenderer=false;
    bool areaBatchActive=false, areaActive=false, areaFixture=false;
    bool requestPanel=false;fs::path areaReport;
    unsigned areaBatchToken=0, areaToken=0, areaTarget=0;
    unsigned areaSmokeStage=0; ULONGLONG areaBatchStarted=0;
    struct AreaBatch { unsigned target; std::vector<HWND> panels; };
    std::deque<AreaBatch> areaBatches;
    std::deque<unsigned> panelTargets;
    bool areaCallPending=false, areaFirstCall=false;
    ULONGLONG areaStarted=0;
    fs::path areaSmokeReport;
    HFONT font{}, bold{}, heading{};
    UINT dpi = 96;
    fs::path folder, smokeReport, loginReport;
    std::wstring startupLoginCard;
    std::vector<bhl::Account> accounts;
    int selected = -1;
    bool readOnly = false, busy = false, closing = false, keepSmokeOpen = false;
    bool gameOnly = false;
    bool editorOpen = false, browserShown = false;
    bool gamesVisible = false, fixtureOnly = false;
    HWND hostWindow{};
    DWORD hostProcessId{};
    fs::path hostSmokeReport;
    fs::path graphicsSmokeReport;
    fs::path sessionReportDir;
    std::vector<std::wstring> startupCards;
    int focusedGame = -1, autoGridGame = -1;
    unsigned fixtureTicks = 0, hostSmokeStage = 0, survivorTicks = 0;
    bool fixtureQueryPending = false;
    ULONGLONG hostSmokeStarted = 0;
    struct GameProcess {
        std::wstring key; HANDLE handle{}; std::wstring name, ecoRate;
        DWORD processId{}; HWND panel{}, label{}, closeButton{}, focusButton{}, child{},fragmentButton{},fragmentText{};
        bool fragmentsShown=false,inventoryCurrent=false;
        bool active = true, ready = false, stopping = false, areaCapable=false,ecoCapable=false,inventoryCapable=false; unsigned ticks = 0;
        bool travelCapable=false,travelNames=false,bossCapable=false;
        uint64_t bossMask=0; ULONGLONG bossBoardAt=0;
        std::wstring bossLabel,bossPathLabel; int seenBossMap=-1,seenBossArea=0;
        int resolvedMap=-1;
        unsigned travelToken=0;
        bhl::AreaResult travelResult=bhl::AreaResult::Pending;
        unsigned areaRequest=0, fixtureArea=0, fixtureRequests=0;
        bhl::AreaResult areaResult=bhl::AreaResult::Pending;
        ULONGLONG started = 0;
    };
    std::vector<GameProcess> gameProcesses;
    unsigned generation = 0, smokeRegistrationRequests = 0;
    UINT64 navigation = 0;
    std::optional<bhl::Account> pending;
    bool openingGame = false, websiteAuthenticated = false, gamePage = false, resumeClicked = false, gameAuthenticated = false;
    bool graphicsPreparing = false, graphicsApplied = false;
    bool pollInFlight = false, capturePending = false, worldEntered = false, loginSubmitted = false;
    unsigned captureToken = 0, ocrAttempts = 0;
    long captureWidth = 0, captureHeight = 0;
    std::future<bhl::ResumeButton> ocrFuture;
    ComPtr<ICoreWebView2Environment> environment;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> web;
    EventRegistrationToken navStart{}, navDone{}, failed{}, popup{}, request{};
    EventRegistrationToken graphicsMessage{};

    int D(int value) const { return MulDiv(value, static_cast<int>(dpi), 96); }
    bool Smoke() const { return !smokeReport.empty(); }
    void Status(const std::wstring& text) { if (!closing) SetWindowTextW(status, text.c_str()); }
    HWND Control(const wchar_t* klass, const wchar_t* text, DWORD style, int id = 0, DWORD ex = 0) {
        auto h = CreateWindowExW(ex, klass, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
            window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        if (!h) throw std::runtime_error("Cannot create Windows control.");
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        return h;
    }
    std::wstring Text(HWND control) const {
        int count = GetWindowTextLengthW(control);
        std::wstring value(static_cast<size_t>(count) + 1, L'\0');
        GetWindowTextW(control, value.data(), count + 1);
        value.resize(count);
        return value;
    }
    void WriteEditor(const bhl::Account& a) {
        SetWindowTextW(name, a.name.c_str()); SetWindowTextW(email, a.email.c_str());
        SetWindowTextW(password, a.password.c_str()); SetWindowTextW(confirm, a.password.c_str());
    }
    std::optional<bhl::Account> ReadEditor() {
        bhl::Account a{Text(name), Text(email), Text(password)};
        auto repeat = Text(confirm);
        bool match = repeat == a.password;
        bhl::Clear(repeat);
        auto error = bhl::Validate(a);
        if (!match) error = L"Hai lần nhập mật khẩu chưa giống nhau.";
        if (!error.empty()) { Status(error); bhl::Clear(a.password); return {}; }
        return a;
    }
    void RefreshCards() {
        SendMessageW(cards, LB_RESETCONTENT, 0, 0);
        for (const auto& a : accounts) {
            auto label = a.name + L" — " + (a.email.empty() ? L"Không có email" : a.email);
            SendMessageW(cards, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
        SendMessageW(cards, LB_SETCURSEL, selected, 0);
        EnableWindow(remove, !readOnly && selected >= 0);
        if (edit) EnableWindow(edit, selected >= 0);
        if (game) EnableWindow(game, web && selected >= 0 && !busy);
        auto label = L"TÀI KHOẢN ĐÃ LƯU · " + std::to_wstring(accounts.size());
        SetWindowTextW(cardsLabel, label.c_str());
    }
    void SelectCard() {
        selected = static_cast<int>(SendMessageW(cards, LB_GETCURSEL, 0, 0));
        if (selected >= 0 && static_cast<size_t>(selected) < accounts.size()) {
            if (editorOpen) WriteEditor(accounts[selected]);
            EnableWindow(remove, !readOnly);
            EnableWindow(edit, TRUE);
            EnableWindow(game, web && !busy);
            Status(L"Đã chọn " + accounts[selected].name + L". Bấm Vào game trên card hoặc Mở game & đăng nhập.");
        }
    }
    void New() {
        if (busy) Complete(L"Đã dừng thao tác điền trước đó.");
        selected = -1; WriteEditor({}); browserShown = false; editorOpen = true; gamesVisible = false;
        SetWindowTextW(editorTitle,L"THÊM TÀI KHOẢN");
        RefreshCards(); Resize(); SetFocus(name);
        Status(L"Nhập thông tin một tài khoản. Lưu card chỉ lưu trên máy.");
    }
    void EditSelected() {
        if (selected < 0 || static_cast<size_t>(selected) >= accounts.size()) return;
        if (busy) Complete(L"Đã dừng thao tác điền trước đó.");
        WriteEditor(accounts[selected]); browserShown = false; editorOpen = true; gamesVisible = false;
        SetWindowTextW(editorTitle,L"SỬA TÀI KHOẢN"); Resize(); SetFocus(name);
    }
    void ClosePanel() {
        inventoryVisible=false;
        if (busy) Complete(L"Đã đóng trang và dừng thao tác điền.");
        editorOpen = false; browserShown = false; WriteEditor({}); Resize(); SetFocus(cards);
    }
    void Save() {
        if (readOnly) return;
        auto a = ReadEditor(); if (!a) return;
        for (size_t i = 0; i < accounts.size(); ++i) {
            if (static_cast<int>(i) != selected && _wcsicmp(a->name.c_str(), accounts[i].name.c_str()) == 0) {
                Status(L"Tên tài khoản này đã có card. Chọn card đó để sửa."); return;
            }
        }
        if (selected < 0 && accounts.size() >= bhl::MaxAccounts) { Status(L"Kho lưu trữ đã đầy."); return; }
        auto updated = accounts;
        int next = selected;
        if (selected >= 0) updated[selected] = *a;
        else { updated.push_back(*a); next = static_cast<int>(updated.size()) - 1; }
        try {
            bhl::Save(folder / L"accounts.bin", updated);
            for (auto& old : accounts) bhl::Clear(old.password);
            accounts = std::move(updated); selected = next; RefreshCards();
            ClosePanel();
            Status(L"Đã lưu card được mã hóa trên máy. Chưa tạo tài khoản trên website.");
        } catch (const std::exception& e) { Status(bhl::ErrorText(e)); }
        for (auto& old : updated) bhl::Clear(old.password);
        bhl::Clear(a->password);
    }
    void Delete() {
        if (readOnly || selected < 0 || static_cast<size_t>(selected) >= accounts.size()) return;
        if (MessageBoxW(window, L"Xóa card khỏi kho trên máy? Tài khoản trên website không bị thay đổi.",
            L"Xóa card", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;
        auto updated = accounts;
        bhl::Clear(updated[selected].password);
        updated.erase(updated.begin() + selected);
        try {
            bhl::Save(folder / L"accounts.bin", updated);
            for (auto& old : accounts) bhl::Clear(old.password);
            accounts = std::move(updated); selected = -1; ClosePanel(); RefreshCards(); Status(L"Đã xóa card trên máy.");
        } catch (const std::exception& e) { Status(bhl::ErrorText(e)); }
        for (auto& old : updated) bhl::Clear(old.password);
    }
    void FinishSmoke(bool pass) {
        if (!Smoke()) return;
        try {
            if (!smokeReport.parent_path().empty()) fs::create_directories(smokeReport.parent_path());
            std::ofstream report(smokeReport, std::ios::binary);
            report << "{\"passed\":" << (pass && smokeRegistrationRequests == 0 ? "true" : "false")
                   << ",\"registrationRequests\":" << smokeRegistrationRequests
                   << ",\"check\":\"live form values, empty email, agreement unchecked; no registration submission\"}\n";
        } catch (...) {}
        if (!keepSmokeOpen) PostMessageW(window, WM_CLOSE, 0, 0);
    }
    void Complete(const std::wstring& message, bool pass = false) {
        bool wasGame = openingGame;
        KillTimer(window, 1); KillTimer(window, 2); busy = false; openingGame = false; pollInFlight = false;
        if (pending) bhl::Clear(pending->password);
        pending.reset();
        EnableWindow(open, web != nullptr);
        if (game) EnableWindow(game, web && selected >= 0);
        if (cards) InvalidateRect(cards,nullptr,TRUE);
        Status(message);
        if(!graphicsSmokeReport.empty()) {
            std::ofstream report(graphicsSmokeReport,std::ios::binary);
            auto escaped=bhl::JsString(message);std::string ascii;for(wchar_t c:escaped)ascii+=static_cast<char>(c);
            report << "{\"version\":\"1.11.22\",\"passed\":" << (pass?"true":"false")
                << ",\"graphicsDefaultsApplied\":" << (graphicsApplied?"true":"false")
                << ",\"browserMuted\":" << (BrowserMuted()?"true":"false") << ",\"message\":" << ascii << "}\n";
            report.close();PostMessageW(window,WM_CLOSE,0,0);return;
        }
        if (gameOnly && hostWindow && wasGame) {
            PostMessageW(GetAncestor(hostWindow,GA_ROOT),GameReadyMessage,reinterpret_cast<WPARAM>(hostWindow),pass ? 1 : 0);
        }
        if (wasGame && !loginReport.empty()) {
            if (!loginReport.parent_path().empty()) fs::create_directories(loginReport.parent_path());
            std::ofstream report(loginReport, std::ios::binary);
            auto escaped = bhl::JsString(message);
            std::string ascii; ascii.reserve(escaped.size());
            for (wchar_t c : escaped) ascii += static_cast<char>(c);
            report << "{\"websiteAuthenticated\":" << (websiteAuthenticated ? "true" : "false")
                << ",\"gameAuthenticated\":" << (gameAuthenticated ? "true" : "false")
                << ",\"graphicsDefaultsApplied\":" << (graphicsApplied ? "true" : "false")
                << ",\"resumeClicked\":" << (resumeClicked ? "true" : "false")
                << ",\"worldEntered\":" << (worldEntered ? "true" : "false")
                << ",\"passed\":" << (pass ? "true" : "false")
                << ",\"message\":" << ascii << "}\n";
            report.close();
            if (!keepSmokeOpen) PostMessageW(window, WM_CLOSE, 0, 0);
        } else FinishSmoke(pass);
    }
    void Open() {
        if (busy || !web) return;
        auto a = ReadEditor(); if (!a) { if (Smoke()) FinishSmoke(false); return; }
        pending = std::move(a); busy = true; navigation = 0; ++generation;
        editorOpen = false; browserShown = true; gamesVisible = false; Resize();
        EnableWindow(open, FALSE);
        Status(L"Đang mở trang đăng ký cho " + pending->name + L"…");
        SetTimer(window, 1, 30000, nullptr);
        if (FAILED(web->Navigate(bhl::RegistrationUrl))) Complete(L"Không mở được trang đăng ký.");
    }
    std::wstring FillSource(int id = 101) {
        HMODULE module = GetModuleHandleW(nullptr);
        auto resource = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!resource) throw std::runtime_error("Embedded fill script is missing.");
        auto bytes = static_cast<const char*>(LockResource(LoadResource(module, resource)));
        int size = static_cast<int>(SizeofResource(module, resource));
        int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, size, nullptr, 0);
        if (count <= 0) throw std::runtime_error("Invalid fill script encoding.");
        std::wstring source(count, L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, size, source.data(), count);
        return source;
    }
    void Fill() {
        if (!pending || !busy) return;
        unsigned token = generation;
        std::wstring script;
        try {
            const auto& a = *pending;
            auto data = L"{account:" + bhl::JsString(a.name) + L",email:" + bhl::JsString(a.email)
                + L",password:" + bhl::JsString(a.password) + L",password2:" + bhl::JsString(a.password) + L"}";
            script = FillSource() + L"\n(() => {const data=" + data + L";const r=fillRegistrationForm(data);"
                L"if(!r.ok)return 'ERROR: '+r.message;"
                L"const f=document.querySelector('form#dang-ky');"
                L"if(!f||['account','email','password','password2'].some(k=>f.elements.namedItem(k).value!==data[k]))"
                L"return 'ERROR: Giá trị trên trang không khớp.';";
            if (Smoke()) script += L"if(f.elements.namedItem('agree').checked)return 'ERROR: Ô đồng ý đã thay đổi.';";
            script += L"return 'OK: '+r.message;})();";
            bhl::Clear(data);
        } catch (const std::exception& e) { Complete(bhl::ErrorText(e)); return; }
        HRESULT hr = web->ExecuteScript(script.c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [this, token](HRESULT error, LPCWSTR result) -> HRESULT {
                if (closing || token != generation || !busy) return S_OK;
                if (FAILED(error) || !result) Complete(L"Không thực thi được thao tác điền. Hãy thử mở lại trang.");
                else {
                    auto text = bhl::JsonStringValue(result);
                    bool ok = text.starts_with(L"OK: ");
                    Complete(text.starts_with(L"OK: ") ? text.substr(4) : text.starts_with(L"ERROR: ") ? text.substr(7) : text, ok);
                }
                return S_OK;
            }).Get());
        bhl::Clear(script);
        if (FAILED(hr)) Complete(L"Không gửi được thao tác điền đến trình duyệt.");
    }
    void StartGame() {
        if (gameOnly) { StartGameInView(); return; }
        if (selected < 0 || static_cast<size_t>(selected) >= accounts.size()) { Status(L"Chọn một card đã lưu để mở game."); return; }
        const auto& account = accounts[selected];
        auto key = bhl::GameWindowClass(folder,account.name);
        for (size_t i=0;i<gameProcesses.size();++i) {
            auto& g = gameProcesses[i];
            if (g.key == key && g.active) {
                if(g.stopping){Status(L"Card đang đóng. Hãy mở lại sau khi phiên này thoát.");return;}
                gamesVisible = true; focusedGame = static_cast<int>(i); autoGridGame = -1;
                Resize(); if (g.child) PostMessageW(g.child,GameFocusMessage,0,0);
                Status(L"Đã chọn màn hình " + account.name + L" trong Manager."); return;
            }
        }
        if (gameProcesses.size() >= bhl::MaxAccounts) { Status(L"Không thể mở thêm ô game trong phiên này."); return; }
        GameProcess slot; slot.key = key; slot.name = account.name; slot.started = GetTickCount64();
        slot.panel = CreateWindowExW(0,GameHostClass,L"",WS_CHILD|WS_CLIPCHILDREN|WS_CLIPSIBLINGS,0,0,800,600,window,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!slot.panel) { Status(L"Không tạo được vùng hiển thị game."); return; }
        int index = static_cast<int>(gameProcesses.size());
        slot.label = Control(L"STATIC",account.name.c_str(),SS_LEFT);
        slot.fragmentButton=Control(L"BUTTON",L"Check mảnh",WS_TABSTOP,1000+index*3+2);
        slot.fragmentText=Control(L"EDIT",L"",ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL);
        slot.focusButton = Control(L"BUTTON",L"Phóng to",WS_TABSTOP,1000+index*3);
        slot.closeButton = Control(L"BUTTON",L"Đóng",WS_TABSTOP,1001+index*3);
        gameProcesses.push_back(std::move(slot));
        auto& g = gameProcesses.back();
        gamesVisible = true; editorOpen = false; browserShown = false;
        focusedGame = -1; autoGridGame = -1; Resize();
        // Adopt an older standalone window if one is already running for this card.
        if (auto existing = FindWindowW(key.c_str(),nullptr)) {
            DWORD pid{}; GetWindowThreadProcessId(existing,&pid);
            auto oldStyle = GetWindowLongPtrW(existing,GWL_STYLE);
            auto oldEx = GetWindowLongPtrW(existing,GWL_EXSTYLE);
            SetWindowLongPtrW(existing,GWL_STYLE,(oldStyle & ~static_cast<LONG_PTR>(WS_POPUP|WS_CAPTION|WS_THICKFRAME|WS_SYSMENU|WS_MINIMIZEBOX|WS_MAXIMIZEBOX)) | WS_CHILD | WS_CLIPSIBLINGS);
            SetLastError(ERROR_SUCCESS);
            auto previous = SetParent(existing,g.panel);
            if (!previous && GetLastError() != ERROR_SUCCESS) {
                SetWindowLongPtrW(existing,GWL_STYLE,oldStyle); SetWindowLongPtrW(existing,GWL_EXSTYLE,oldEx);
                g.active = false; DestroyGameControls(g); Resize(); Status(L"Không ghép được phiên cũ. Có thể đóng phiên cũ rồi mở lại card."); return;
            }
            SetWindowLongPtrW(existing,GWL_EXSTYLE,oldEx & ~static_cast<LONG_PTR>(WS_EX_APPWINDOW|WS_EX_WINDOWEDGE));
            g.child = existing; g.processId = pid;
            g.handle = OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
            g.ready = true; focusedGame = -1; autoGridGame = -1;
            SetWindowPos(existing,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
            SetTimer(window,3,250,nullptr); Resize(); Status(L"Đã ghép phiên đang chạy vào Manager."); return;
        }
        std::wstring executable(32768,L'\0');
        DWORD length = GetModuleFileNameW(nullptr,executable.data(),static_cast<DWORD>(executable.size()));
        if (!length || length >= executable.size()) { g.active=false; DestroyGameControls(g); Resize(); Status(L"Không xác định được đường dẫn ứng dụng."); return; }
        executable.resize(length);
        auto command = bhl::QuoteArgument(executable) + L" --data-dir " + bhl::QuoteArgument(folder.wstring())
            + L" --game-card " + bhl::QuoteArgument(account.name)
            + L" --host-window " + std::to_wstring(reinterpret_cast<UINT_PTR>(g.panel))
            + L" --host-process " + std::to_wstring(GetCurrentProcessId());
        if (!hostSmokeReport.empty() || !areaSmokeReport.empty() || !inventorySmokeReport.empty() || !restartSmokeReport.empty()) command += L" --host-fixture";
        if (!areaSmokeReport.empty()) command += L" --area-fixture";
        if(!inventorySmokeReport.empty())command+=L" --inventory-fixture";
        command+=L" --eco-mode "+std::to_wstring(ecoMode);
        if(softwareRenderer)command+=L" --software-rendering";
        if(!ecoReportDir.empty())command+=L" --eco-report-dir "+bhl::QuoteArgument(ecoReportDir.wstring());
        if (!sessionReportDir.empty()) command += L" --login-report " + bhl::QuoteArgument((sessionReportDir/(bhl::AccountKey(account.name)+L".json")).wstring()) + L" --keep-open";
        if(!sessionReportDir.empty())command+=L" --area-report "+bhl::QuoteArgument((sessionReportDir/(bhl::AccountKey(account.name)+L"-area.json")).wstring());
        STARTUPINFOW startup{sizeof(startup)};
        startup.dwFlags = STARTF_USESHOWWINDOW; startup.wShowWindow = SW_SHOWNOACTIVATE;
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&process)) {
            g.active=false; DestroyGameControls(g); Resize();
            Status(L"Không mở được cửa sổ game. Mã lỗi Windows: " + std::to_wstring(GetLastError())); return;
        }
        CloseHandle(process.hThread);
        g.handle = process.hProcess; g.processId = process.dwProcessId;
        SetTimer(window,3,250,nullptr);
        Status(L"Đang tải ô game " + account.name + L". Các phiên khác vẫn độc lập.");
    }
    void DestroyGameControls(GameProcess& g) {
        for (HWND control : {g.panel,g.label,g.focusButton,g.closeButton,g.fragmentButton,g.fragmentText}) if (IsWindow(control)) DestroyWindow(control);
        g.panel = g.label = g.focusButton = g.closeButton = g.fragmentButton = g.fragmentText = nullptr;
    }
    void CloseGame(size_t index) {
        if (index >= gameProcesses.size()) return;
        auto& g = gameProcesses[index];
        if (!g.active) return;
        g.stopping = true;
        if (g.child && IsWindow(g.child)) PostMessageW(g.child,WM_CLOSE,0,0);
        if (focusedGame == static_cast<int>(index)) focusedGame = -1;
        if (autoGridGame == static_cast<int>(index)) autoGridGame = -1;
        Resize();
    }
    void GameNotice(HWND panel,bool ready,unsigned ticks=0) {
        for (size_t i=0;i<gameProcesses.size();++i) {
            auto& g = gameProcesses[i];
            if (g.panel != panel || !g.active || g.stopping) continue;
            if (ticks) g.ticks = ticks;
            else {
                g.ready = ready;
                if (autoGridGame == static_cast<int>(i)) { focusedGame = -1; autoGridGame = -1; Resize(); }
            }
            return;
        }
    }
    void PollGames() {
        bool changed = false;
        for (auto& g : gameProcesses) {
            if (!g.active) continue;
            if (g.handle && WaitForSingleObject(g.handle,0) == WAIT_OBJECT_0) {
                CloseHandle(g.handle); g.handle=nullptr; g.active=false;
                if(areaBatchActive&&g.areaRequest==areaBatchToken&&g.areaResult==bhl::AreaResult::Pending)g.areaResult=bhl::AreaResult::Closed;
                DestroyGameControls(g); changed=true; continue;
            }
            if (!g.child && IsWindow(g.panel)) {
                struct Search { DWORD pid; const wchar_t* key; HWND result; } search{g.processId,g.key.c_str(),nullptr};
                EnumChildWindows(g.panel,[](HWND candidate,LPARAM value)->BOOL {
                    auto& s = *reinterpret_cast<Search*>(value); DWORD pid{}; GetWindowThreadProcessId(candidate,&pid);
                    wchar_t klass[256]{}; GetClassNameW(candidate,klass,256);
                    if (pid == s.pid && wcscmp(klass,s.key)==0) { s.result=candidate; return FALSE; } return TRUE;
                },reinterpret_cast<LPARAM>(&search));
                if (search.result) { g.child=search.result; changed=true;
                    if(g.bossCapable)SyncBossMode(g);
                    if(g.ecoCapable)PostMessageW(g.child,EcoModeMessage,ecoMode,0); }
            }
            if (g.stopping && g.child && IsWindow(g.child)) PostMessageW(g.child,WM_CLOSE,0,0);
            if (!g.child && GetTickCount64()-g.started > 30000 && !g.stopping) {
                SetWindowTextW(g.label,(g.name+L" — chưa tải được").c_str());
            }
        }
        if (changed) Resize();
        UpdateTravelStatus();
        if(lookupPanel&&GetTickCount64()-lookupStarted>8000){lookupPanel=nullptr;Status(L"Game chưa trả kết quả dò tên.");}
        if(areaBatchActive)UpdateAreaBatch();
        if(!areaBatchActive&&!areaBatches.empty())DispatchAreaBatch();
        if (!hostSmokeReport.empty()) PollHostSmoke();
        if (!areaSmokeReport.empty()) PollAreaSmoke();
        if (!restartSmokeReport.empty()) PollRestartSmoke();
    }
    void LayoutGames(int width,int height) {
        std::vector<size_t> shown;
        for (size_t i=0;i<gameProcesses.size();++i) if (gameProcesses[i].active && !gameProcesses[i].stopping) shown.push_back(i);
        auto text = L"Màn hình game ("+std::to_wstring(shown.size())+L")"; SetWindowTextW(gamesTab,text.c_str());
        bool focused = focusedGame >= 0 && static_cast<size_t>(focusedGame)<gameProcesses.size() && gameProcesses[focusedGame].active && !gameProcesses[focusedGame].stopping;
        int columns = shown.size() <= 1 || width < 950 ? 1 : shown.size() <= 4 || width < 1500 ? 2 : 3;
        int rows = std::max(1,static_cast<int>((shown.size()+columns-1)/columns));
        int cellW = std::max(1,(width-48-(columns-1)*10)/columns);
        int cellH = std::max(1,(height-250-(rows-1)*10)/rows);
        for (size_t order=0;order<shown.size();++order) {
            size_t index=shown[order]; auto& g=gameProcesses[index];
            bool visible=gamesVisible && (!focused || focusedGame==static_cast<int>(index));
            for (HWND h : {g.panel,g.label,g.focusButton,g.closeButton,g.fragmentButton}) if (h) ShowWindow(h,visible ? SW_SHOWNA : SW_HIDE);
            if (g.child && IsWindow(g.child)) PostMessageW(g.child,GameVisibilityMessage,visible,0);
            ShowWindow(g.fragmentText,visible&&g.fragmentsShown?SW_SHOWNA:SW_HIDE);
            if (!visible) continue;
            int x=24+static_cast<int>(order%columns)*(cellW+10), y=194+static_cast<int>(order/columns)*(cellH+10);
            int w=cellW,h=cellH;
            if (focused) { x=24;y=194;w=width-48;h=height-250; }
            MoveWindow(g.label,D(x+8),D(y+7),D(std::max(1,w-231)),D(22),TRUE);
            MoveWindow(g.focusButton,D(x+w-138),D(y+2),D(76),D(28),TRUE);
            SetWindowTextW(g.focusButton,focused ? L"Về lưới" : L"Phóng to");
            MoveWindow(g.closeButton,D(x+w-58),D(y+2),D(54),D(28),TRUE);
            MoveWindow(g.fragmentButton,D(x+w-222),D(y+2),D(80),D(28),TRUE);
            const int info=g.fragmentsShown?std::clamp(h/3,0,std::min(72,std::max(0,h-35))):0;
            if(info)MoveWindow(g.fragmentText,D(x),D(y+34),D(w),D(info),TRUE);
            MoveWindow(g.panel,D(x),D(y+34+info),D(w),D(std::max(1,h-34-info)),TRUE);
            if (g.child && IsWindow(g.child)) { RECT r{};GetClientRect(g.panel,&r); MoveWindow(g.child,0,0,r.right,r.bottom,TRUE); ShowWindow(g.child,SW_SHOWNA); }
        }
        for (auto& g : gameProcesses) if (g.active && g.stopping) for(HWND h:{g.panel,g.label,g.focusButton,g.closeButton,g.fragmentButton,g.fragmentText}) if(h) ShowWindow(h,SW_HIDE);
    }
    bool BrowserMuted() const {
        ComPtr<ICoreWebView2_8> audio;
        BOOL muted = FALSE;
        return web && SUCCEEDED(web.As(&audio)) && SUCCEEDED(audio->get_IsMuted(&muted)) && muted;
    }
    void StartHostSmoke() {
        accounts={{L"fixture_one",L"",L"LocalFixture_123!"},{L"fixture_two",L"",L"LocalFixture_123!"}};
        RefreshCards();hostSmokeStarted=GetTickCount64();
        selected=0;StartGame();selected=1;StartGame();focusedGame=-1;autoGridGame=-1;Resize();
    }
    void WriteHostSmoke(bool passed) {
        std::ofstream report(hostSmokeReport,std::ios::binary);
        report << "{\"version\":\"1.11.22\",\"passed\":" << (passed?"true":"false")
            << ",\"allWebViewsMuted\":" << (passed?"true":"false")
            << ",\"embeddedGames\":2,\"distinctProcesses\":" << (gameProcesses.size()==2&&gameProcesses[0].processId!=gameProcesses[1].processId?"true":"false")
            << ",\"browserContextsRan\":" << (hostSmokeStage>0?"true":"false")
            << ",\"gridAndFocusVerified\":" << (hostSmokeStage>0?"true":"false")
            << ",\"closeOnePreservedOther\":" << (passed?"true":"false") << ",\"childProcessIds\":[";
        for(size_t i=0;i<gameProcesses.size();++i){if(i)report<<',';report<<gameProcesses[i].processId;}
        report << "]}\n";report.close();PostMessageW(window,WM_CLOSE,0,0);
    }
    void PollHostSmoke() {
        if(GetTickCount64()-hostSmokeStarted>45000){WriteHostSmoke(false);return;}
        if(gameProcesses.size()!=2)return;
        auto& a=gameProcesses[0];auto& b=gameProcesses[1];
        if(hostSmokeStage==0&&a.ticks>=4&&b.ticks>=4&&a.child&&b.child){
            focusedGame=-1;autoGridGame=-1;Resize();
            RECT ar{},br{},overlap{};GetWindowRect(a.child,&ar);GetWindowRect(b.child,&br);
            bool hosted=GetParent(a.child)==a.panel&&GetParent(b.child)==b.panel&&GetAncestor(a.child,GA_ROOT)==window&&GetAncestor(b.child,GA_ROOT)==window;
            bool grid=IsWindowVisible(a.child)&&IsWindowVisible(b.child)&&!IntersectRect(&overlap,&ar,&br);
            focusedGame=0;Resize();RECT expanded{};GetWindowRect(a.child,&expanded);
            bool focus=IsWindowVisible(a.child)&&!IsWindowVisible(b.child)&&expanded.right-expanded.left>ar.right-ar.left;
            focusedGame=-1;Resize();
            if(!hosted||!grid||!focus||a.processId==b.processId||!BrowserMuted()){WriteHostSmoke(false);return;}
            hostSmokeStage=1;survivorTicks=b.ticks;CloseGame(0);
        }else if(hostSmokeStage==1&&!a.active&&b.active&&b.ticks>survivorTicks+2){WriteHostSmoke(true);}
    }
    void StartFixturePage() {
        if(areaFixture){StartAreaFixture();return;}
        auto page=L"<!doctype html><meta charset='utf-8'><style>body{font:24px Segoe UI;background:#193651;color:white;padding:32px}input{font:20px Segoe UI;padding:12px}</style><h1 id='card'>"+startupLoginCard+
            L"</h1><p>Local embedded fixture; no website requests.</p><input id='state' value='"+startupLoginCard+L"'><p id='ticks'>0</p><script>window.fixtureTicks=0;setInterval(()=>{document.getElementById('ticks').textContent=++window.fixtureTicks},100);</script>";
        web->NavigateToString(page.c_str());SetTimer(window,4,250,nullptr);Status(L"Phiên thử cục bộ, không đăng nhập website.");
    }
    void PollFixturePage() {
        if(!web||closing||fixtureQueryPending||!BrowserMuted())return;fixtureQueryPending=true;
        auto script=L"(() => {const expected="+bhl::JsString(startupLoginCard)+L";return document.getElementById('card')?.textContent===expected && document.getElementById('state')?.value===expected ? (window.fixtureTicks||0) : 0;})()";
        if(areaFixture)script=L"((window.fixtureTicks||0)*65536+(window.fixtureRequests||0)*256+(window.fixtureArea||0))";
        HRESULT hr=web->ExecuteScript(script.c_str(),Callback<ICoreWebView2ExecuteScriptCompletedHandler>([this](HRESULT error,LPCWSTR value)->HRESULT{
            if(closing)return S_OK;fixtureQueryPending=false;
            if(SUCCEEDED(error)&&value&&hostWindow){unsigned packed=wcstoul(value,nullptr,10),ticks=areaFixture?packed/65536:packed;
                if(areaFixture)PostMessageW(GetAncestor(hostWindow,GA_ROOT),FixtureAreaMessage,reinterpret_cast<WPARAM>(hostWindow),packed%65536);
                if(ticks){
                if(!fixtureTicks)PostMessageW(GetAncestor(hostWindow,GA_ROOT),GameReadyMessage,reinterpret_cast<WPARAM>(hostWindow),1);
                fixtureTicks=ticks;PostMessageW(GetAncestor(hostWindow,GA_ROOT),FixtureTickMessage,reinterpret_cast<WPARAM>(hostWindow),ticks);
            }}return S_OK;
        }).Get());if(FAILED(hr))fixtureQueryPending=false;
    }
    void StartGameInView() {
        if (busy || !web) return;
        if (selected < 0 || static_cast<size_t>(selected) >= accounts.size()) { Status(L"Chọn một card đã lưu để vào game."); return; }
        pending = accounts[selected]; busy = true; openingGame = true; ++generation; navigation = 0;
        websiteAuthenticated = false; gamePage = false; resumeClicked = false; worldEntered = false; gameAuthenticated = false;
        pollInFlight = false; capturePending = false; loginSubmitted = false; ocrAttempts = 0;
        graphicsPreparing = false; graphicsApplied = false;
        EnableWindow(open, FALSE); EnableWindow(game, FALSE); if (cards) InvalidateRect(cards,nullptr,TRUE);
        Status(L"Đang đăng nhập website bằng " + pending->name + L"…");
        SetTimer(window,1,180000,nullptr);
        if (FAILED(web->Navigate(bhl::LoginUrl))) Complete(L"Không mở được trang đăng nhập.");
    }
    void PrepareGraphics() {
        graphicsPreparing = true; KillTimer(window,2);
        Status(L"Đang lưu cài đặt hiển thị, đồ họa và tự động cho tài khoản…");
        auto prefix = bhl::JsString(L"BHL_GRAPHICS|"+std::to_wstring(generation)+L"|");
        auto account = bhl::JsString(pending ? pending->name : L"preset_fixture");
        auto script = FillSource(103)+L"\nBhlGraphics.apply("+account+L").then(()=>chrome.webview.postMessage("+prefix+
            L"+'OK')).catch(e=>chrome.webview.postMessage("+prefix+L"+'ERROR: '+String(e.message||e)));";
        if (FAILED(web->ExecuteScript(script.c_str(),nullptr))) Complete(L"Không chuẩn bị được preset đồ họa.");
    }
    void SubmitLogin() {
        if (!pending || !openingGame || loginSubmitted) return;
        loginSubmitted = true;
        unsigned token = generation;
        auto data = L"{account:" + bhl::JsString(pending->name) + L",password:" + bhl::JsString(pending->password) + L"}";
        auto script = FillSource(102) + L"\nstartAccountLogin(" + data + L");";
        HRESULT hr = web->ExecuteScript(script.c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [this,token](HRESULT error,LPCWSTR result) -> HRESULT {
                if (closing || token != generation || !openingGame) return S_OK;
                auto text = result ? bhl::JsonStringValue(result) : L"Không nhận được phản hồi đăng nhập.";
                if (FAILED(error) || text != L"SUBMITTED") Complete(text.starts_with(L"ERROR: ") ? text.substr(7) : text);
                else { SetTimer(window,2,400,nullptr); Status(L"Đã gửi một lượt đăng nhập. Đang chờ website xác nhận…"); }
                return S_OK;
            }).Get());
        bhl::Clear(data); bhl::Clear(script);
        if (FAILED(hr)) Complete(L"Không thực thi được thao tác đăng nhập.");
    }
    void ClickResume(const bhl::ResumeButton& button) {
        if (!openingGame || !pending || resumeClicked) return;
        unsigned token = generation;
        pollInFlight = true;
        auto script = FillSource(102) + L"\ngameBootStatus();";
        HRESULT hr = web->ExecuteScript(script.c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [this,token,button](HRESULT error,LPCWSTR result) -> HRESULT {
                if (closing || token != generation || !openingGame) return S_OK;
                pollInFlight = false;
                if (FAILED(error) || !result) { Complete(L"Không kiểm tra được màn hình game trước khi vào lại."); return S_OK; }
                auto text = bhl::JsonStringValue(result);
                if (text == L"WORLD") { worldEntered = true; gameAuthenticated = true; Complete(L"Đã đăng nhập và vào game: " + pending->name,true); return S_OK; }
                auto expected = L"LOGIN|" + std::to_wstring(captureWidth) + L"|" + std::to_wstring(captureHeight);
                if (text != expected) return S_OK; // A resized or changed screen needs a new observation.
                if (!button.imageWidth || !button.imageHeight) return S_OK;
                double x = button.x * captureWidth / button.imageWidth, y = button.y * captureHeight / button.imageHeight;
                auto coordinates = L",\"x\":" + std::to_wstring(x) + L",\"y\":" + std::to_wstring(y) + L",\"button\":\"left\",\"clickCount\":1}";
                auto down = L"{\"type\":\"mousePressed\"" + coordinates;
                auto up = L"{\"type\":\"mouseReleased\"" + coordinates;
                resumeClicked = true; pollInFlight = true;
                controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
                HRESULT press = web->CallDevToolsProtocolMethod(L"Input.dispatchMouseEvent",down.c_str(),
                    Callback<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>([this,token,up](HRESULT pressed,LPCWSTR) -> HRESULT {
                        if (closing || token != generation || !openingGame) return S_OK;
                        if (FAILED(pressed)) { Complete(L"Chưa bấm được nút vào lại tài khoản trong game."); return S_OK; }
                        HRESULT release = web->CallDevToolsProtocolMethod(L"Input.dispatchMouseEvent",up.c_str(),
                            Callback<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>([this,token](HRESULT released,LPCWSTR) -> HRESULT {
                                if (closing || token != generation || !openingGame) return S_OK;
                                pollInFlight = false;
                                if (FAILED(released)) Complete(L"Không hoàn tất được thao tác bấm vào game.");
                                else Status(L"Đã bấm vào lại " + pending->name + L". Đang chờ game xác nhận…");
                                return S_OK;
                            }).Get());
                        if (FAILED(release)) Complete(L"Không hoàn tất được thao tác bấm vào game.");
                        return S_OK;
                    }).Get());
                if (FAILED(press)) Complete(L"Chưa gửi được thao tác vào lại tài khoản.");
                return S_OK;
            }).Get());
        if (FAILED(hr)) { pollInFlight = false; Complete(L"Không kiểm tra được màn hình game."); }
    }
    void CaptureResume(long width,long height) {
        if (capturePending || ocrFuture.valid() || !pending || (hostWindow && !IsWindowVisible(window))) return;
        if (++ocrAttempts > 60) { Complete(L"Đã đăng nhập website, nhưng chưa nhận diện được màn hình game. Hãy kiểm tra ô game và thao tác bằng tay nếu cần."); return; }
        capturePending = true; captureToken = generation; captureWidth = width; captureHeight = height;
        unsigned token = generation;
        ComPtr<IStream> stream;
        if (FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream))) { capturePending = false; Complete(L"Không chụp được màn hình game để nhận diện nút."); return; }
        HRESULT hr = web->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG,stream.Get(),
            Callback<ICoreWebView2CapturePreviewCompletedHandler>([this,token,stream](HRESULT error) -> HRESULT {
                if (closing || token != generation || !openingGame) return S_OK;
                capturePending = false;
                STATSTG stat{}; HGLOBAL global{};
                if (FAILED(error) || FAILED(stream->Stat(&stat,STATFLAG_NONAME)) || stat.cbSize.QuadPart > 32 * 1024 * 1024 ||
                    FAILED(GetHGlobalFromStream(stream.Get(),&global))) { Complete(L"Không đọc được ảnh màn hình game."); return S_OK; }
                auto bytes = static_cast<unsigned char*>(GlobalLock(global));
                if (!bytes) { Complete(L"Không đọc được ảnh màn hình game."); return S_OK; }
                std::vector<unsigned char> png(bytes,bytes + static_cast<size_t>(stat.cbSize.QuadPart)); GlobalUnlock(global);
                if (!loginReport.empty()) {
                    auto imageFile = loginReport; imageFile.replace_extension(L".png");
                    std::ofstream image(imageFile,std::ios::binary);
                    image.write(reinterpret_cast<const char*>(png.data()),static_cast<std::streamsize>(png.size()));
                }
                auto account = pending->name;
                ocrFuture = std::async(std::launch::async,[png=std::move(png),account]() mutable { return bhl::FindResumeButton(std::move(png),account); });
                return S_OK;
            }).Get());
        if (FAILED(hr)) { capturePending = false; Complete(L"Không chụp được vùng game."); }
    }
    void PollLogin() {
        if (ocrFuture.valid() && ocrFuture.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
            auto found = ocrFuture.get();
            if (openingGame && captureToken == generation) {
                if (!loginReport.empty()) {
                    auto textFile = loginReport; textFile.replace_extension(L".ocr.json");
                    std::ofstream debug(textFile,std::ios::binary);
                    for (wchar_t c : bhl::JsString(found.observations)) debug.put(static_cast<char>(c));
                }
                if (!found.error.empty()) { Complete(found.error); return; }
                if (found.characterSelection && websiteAuthenticated) {
                    gameAuthenticated = true;
                    Complete(L"Đã đăng nhập " + pending->name + L". Chọn hoặc tạo nhân vật trong game để tiếp tục.",true); return;
                }
                if (found.found && !resumeClicked) { ClickResume(found); return; }
            }
        }
        if (!openingGame || !busy || !pending || pollInFlight || (websiteAuthenticated && !gamePage)) return;
        unsigned token = generation; pollInFlight = true;
        auto script = FillSource(102) + (gamePage ? L"\ngameBootStatus();" : L"\naccountLoginStatus(" + bhl::JsString(pending->name) + L");");
        HRESULT hr = web->ExecuteScript(script.c_str(), Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [this,token](HRESULT error,LPCWSTR result) -> HRESULT {
                if (closing || token != generation || !openingGame) return S_OK;
                pollInFlight = false;
                if (FAILED(error) || !result) return S_OK; // Navigation can briefly replace the document.
                auto text = bhl::JsonStringValue(result);
                if (text.starts_with(L"ERROR: ")) { Complete(text.substr(7)); return S_OK; }
                if (text == L"AUTHENTICATED") {
                    websiteAuthenticated = true;
                    PrepareGraphics();
                } else if (text == L"WORLD") {
                    worldEntered = true; gameAuthenticated = true; Complete(L"Đã đăng nhập và vào game: " + pending->name,true);
                } else if (text.starts_with(L"LOGIN|")) {
                    auto separator = text.find(L'|',6);
                    if (separator != std::wstring::npos) {
                        long width = wcstol(text.c_str()+6,nullptr,10), height = wcstol(text.c_str()+separator+1,nullptr,10);
                        if (width > 0 && height > 0 && width <= 16384 && height <= 16384) CaptureResume(width,height);
                    }
                }
                return S_OK;
            }).Get());
        if (FAILED(hr)) pollInFlight = false;
    }
    #include "area_app.inc"
    #include "map_travel.inc"
    #include "map_list.inc"
    #include "boss_app.inc"
    #include "eco_app.inc"
    #include "fragment_app.inc"
    #include "inventory_app.inc"
    #include "inventory_smoke.inc"
    #include "manager_update.inc"
    void Resize() {
        if (!window) return;
        RECT r{}; GetClientRect(window, &r);
        if (gameOnly) {
            int footer = D(requestPanel?80:40);
            MoveWindow(status,D(12),std::max(0L,r.bottom - footer + D(4)),std::max(1L,r.right - D(requestPanel?276:24)),D(requestPanel?64:32),TRUE);
            if(requestPanel){MoveWindow(areaInput,r.right-D(244),r.bottom-D(74),D(54),D(30),TRUE);MoveWindow(areaApply,r.right-D(178),r.bottom-D(74),D(166),D(30),TRUE);}
            if (controller) { RECT bounds{0,0,r.right,std::max(1L,r.bottom-footer)}; controller->put_Bounds(bounds); controller->put_IsVisible(IsWindowVisible(window)); controller->NotifyParentWindowPositionChanged(); }
            return;
        }
        int w = MulDiv(r.right, 96, static_cast<int>(dpi)), h = MulDiv(r.bottom, 96, static_cast<int>(dpi));
        auto move = [&](HWND control, int x, int y, int width, int height) { MoveWindow(control, D(x), D(y), D(width), D(height), TRUE); };
        auto show = [](HWND control,bool visible) { if (control) ShowWindow(control,visible ? SW_SHOW : SW_HIDE); };
        for (auto control : {nameLabel,name,emailLabel,email,passLabel,password,confirmLabel,confirm,save,open,editorTitle}) show(control,editorOpen && !gamesVisible);
        show(webTitle,browserShown && !gamesVisible);show(webHint,browserShown && !gamesVisible);show(dismiss,(editorOpen || browserShown) && !gamesVisible);
        for(auto control:{cards,cardsLabel,game,edit,remove})show(control,!gamesVisible);
        show(gridButton,gamesVisible);
        for(auto control:{areaLabel,areaInput,areaApply,mapInput,mapSelect,mapAdd,mapEdit,mapDelete,mapListLabel,travelButton,bossToggle,bossMapSelect,bossNameSelect,bossPathToggle})show(control,gamesVisible);
        move(title,24,18,std::min(440,w-470),29); move(subtitle,24,50,std::max(280,w-470),20);
        move(versionLabel,w-422,56,192,22);move(checkUpdates,w-216,54,192,24);
        move(fresh,w-216,22,192,34); move(dismiss,w-366,22,136,34);
        move(accountsTab,24,82,132,30);move(gamesTab,166,82,190,30);move(gridButton,370,82,120,30);
        move(bossToggle,500,82,137,30);move(bossMapSelect,640,82,std::min(240,w-657),225);
        move(areaLabel,24,125,32,22);move(areaInput,61,120,46,30);move(areaApply,117,120,146,30);
        move(mapInput,279,120,210,30);move(travelButton,499,120,174,30);move(mapAdd,683,120,128,30);
        move(mapListLabel,24,161,74,22);move(mapSelect,103,156,170,165);move(mapEdit,283,156,144,30);move(mapDelete,437,156,95,30);
        move(bossNameSelect,542,156,std::min(270,w-687),175);move(bossPathToggle,w-138,156,114,30);
        move(ecoSelect,w-422,22,192,220);show(ecoSelect,!editorOpen&&!browserShown);
        int gridWidth = w-48;
        if (editorOpen) gridWidth = std::max(240,w-428);
        if (browserShown) gridWidth = 300;
        move(cardsLabel,370,86,std::max(1,gridWidth-346),22);show(cardsLabel,!gamesVisible && gridWidth>=520);
        move(cards,24,124,gridWidth,std::max(120,h-242));
        int columns = std::max(1,gridWidth/280);
        SendMessageW(cards,LB_SETCOLUMNWIDTH,D(gridWidth/columns),0);
        move(inventoryButton,538,h-99,146,34);show(inventoryButton,!gamesVisible);
        move(game,24,h-99,220,34); move(edit,258,h-99,126,34); move(remove,398,h-99,126,34);
        move(status,24,h-51,w-48,44);
        int panelX = w-380;
        move(editorTitle,panelX,88,350,24);
        move(nameLabel,panelX,128,350,20); move(name,panelX,151,350,29);
        move(emailLabel,panelX,192,350,20); move(email,panelX,215,350,29);
        move(passLabel,panelX,256,350,20); move(password,panelX,279,350,29);
        move(confirmLabel,panelX,320,350,20); move(confirm,panelX,343,350,29);
        move(save,panelX,394,350,34); move(open,panelX,442,350,36);
        move(webTitle,350,86,w-374,22); move(webHint,350,112,w-374,22);
        if (controller) {
            controller->put_IsVisible(browserShown && !gamesVisible ? TRUE : FALSE);
            if (browserShown && !gamesVisible) { RECT bounds{D(350),D(145),r.right-D(24),r.bottom-D(118)}; controller->put_Bounds(bounds); }
        }
        LayoutGames(w,h);
        InvalidateRect(cards,nullptr,TRUE);
    }
    void Fonts() {
        for (auto f : {font, bold, heading}) if (f) DeleteObject(f);
        font = CreateFontW(-D(14),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        bold = CreateFontW(-D(14),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        heading = CreateFontW(-D(23),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        if (window) {
            for (HWND child = GetWindow(window, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT))
                SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            if (title) SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
            if (cards) SendMessageW(cards, LB_SETITEMHEIGHT, 0, D(58));
        }
    }
    void DrawCard(const DRAWITEMSTRUCT& d) {
        if (d.itemID == static_cast<UINT>(-1) || d.itemID >= accounts.size()) return;
        bool chosen = (d.itemState & ODS_SELECTED) != 0;
        auto brush = CreateSolidBrush(chosen ? RGB(224,235,255) : RGB(255,255,255));
        FillRect(d.hDC, &d.rcItem, brush); DeleteObject(brush);
        RECT border = d.rcItem; InflateRect(&border,-D(3),-D(3));
        auto outline = CreateSolidBrush(chosen ? RGB(147,177,225) : RGB(225,231,239));
        FrameRect(d.hDC,&border,outline); DeleteObject(outline);
        SetBkMode(d.hDC, TRANSPARENT); SetTextColor(d.hDC, RGB(22,40,66));
        RECT text = d.rcItem; text.left += D(12); text.right -= D(100); text.top += D(8); text.bottom = text.top + D(24);
        auto old = SelectObject(d.hDC, bold);
        DrawTextW(d.hDC, accounts[d.itemID].name.c_str(), -1, &text, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(d.hDC, font); text.top += D(25); text.bottom += D(25); text.right = d.rcItem.right - D(12); SetTextColor(d.hDC, RGB(82,99,119));
        auto emailText = accounts[d.itemID].email.empty() ? L"Không có email" : accounts[d.itemID].email.c_str();
        DrawTextW(d.hDC, emailText, -1, &text, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        RECT action{d.rcItem.right - D(92), d.rcItem.top + D(9), d.rcItem.right - D(8), d.rcItem.top + D(35)};
        SetTextColor(d.hDC, busy ? RGB(135,135,135) : RGB(25,85,180));
        DrawTextW(d.hDC,L"Vào game ›",-1,&action,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
        SelectObject(d.hDC, old);
        if (d.itemState & ODS_FOCUS) DrawFocusRect(d.hDC, &d.rcItem);
    }
    void Create() {
        dpi = GetDpiForWindow(window); Fonts();
        if (!gameOnly) {
        title = Control(L"STATIC", L"Bát Hoang Manager", 0);
        SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(heading), TRUE);
        subtitle = Control(L"STATIC", L"Chọn card để vào game · Cuộn ngang để xem thêm", 0);
        versionLabel = Control(L"STATIC", (L"Phiên bản " + std::wstring(bhl::AppVersionText)).c_str(), 0);
        checkUpdates = Control(L"BUTTON", L"Kiểm tra cập nhật", WS_TABSTOP, CheckUpdates);
        nameLabel = Control(L"STATIC", L"Tên tài khoản", 0);
        name = Control(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, Name, WS_EX_CLIENTEDGE);
        emailLabel = Control(L"STATIC", L"Email (không bắt buộc)", 0);
        email = Control(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, Email, WS_EX_CLIENTEDGE);
        passLabel = Control(L"STATIC", L"Mật khẩu", 0);
        password = Control(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, Password, WS_EX_CLIENTEDGE);
        confirmLabel = Control(L"STATIC", L"Nhập lại mật khẩu", 0);
        confirm = Control(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, Confirm, WS_EX_CLIENTEDGE);
        SendMessageW(name, EM_SETLIMITTEXT, 20, 0); SendMessageW(email, EM_SETLIMITTEXT, 254, 0);
        SendMessageW(password, EM_SETLIMITTEXT, 1024, 0); SendMessageW(confirm, EM_SETLIMITTEXT, 1024, 0);
        save = Control(L"BUTTON", L"Lưu card", WS_TABSTOP, SaveCard);
        fresh = Control(L"BUTTON", L"+ Thêm tài khoản", WS_TABSTOP, NewCard);
        accountsTab=Control(L"BUTTON",L"Tài khoản",WS_TABSTOP,AccountsView);
        gamesTab=Control(L"BUTTON",L"Màn hình game (0)",WS_TABSTOP,GamesView);
        gridButton=Control(L"BUTTON",L"Chia lưới",WS_TABSTOP,GridView);
        bossToggle=Control(L"BUTTON",L"Tự vào khu boss",WS_TABSTOP|BS_AUTOCHECKBOX,BossToggle);
        bossMapSelect=Control(WC_COMBOBOXW,L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,BossMap);
        bossNameSelect=Control(WC_COMBOBOXW,L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,BossName);
        bossPathToggle=Control(L"BUTTON",L"Chạy tới boss",WS_TABSTOP|BS_AUTOCHECKBOX,BossPathToggle);
        ReadBossSettings();RefreshBossNames();
        SendMessageW(bossToggle,BM_SETCHECK,bossEnabled?BST_CHECKED:BST_UNCHECKED,0);
        SendMessageW(bossPathToggle,BM_SETCHECK,bossPathEnabled?BST_CHECKED:BST_UNCHECKED,0);
        mapInput=Control(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,0,WS_EX_CLIENTEDGE);
        SendMessageW(mapInput,EM_SETLIMITTEXT,128,0);
        SendMessageW(mapInput,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"Nhập tên bản đồ"));
        mapSelect=Control(WC_COMBOBOXW,L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,MapSelect);
        mapListLabel=Control(L"STATIC",L"Map đã lưu",0);
        mapAdd=Control(L"BUTTON",L"Dò và thêm",WS_TABSTOP,MapAdd);
        mapEdit=Control(L"BUTTON",L"Sửa theo tên đã nhập",WS_TABSTOP,MapEdit);
        mapDelete=Control(L"BUTTON",L"Xóa bản đồ",WS_TABSTOP,MapDelete);
        mapListPath=folder/L"travel-maps.dat";
        if(!areaSmokeReport.empty())
            mapListPath=folder/(L"travel-maps-smoke-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64())+L".dat");
        mapListWritable=ReadMapList(savedMaps);
        if(!mapListWritable)savedMaps.clear();
        RefreshMapList(savedMaps.empty()?-1:0);UseBossDestination();
        travelButton=Control(L"BUTTON",L"Truyền tống tất cả",WS_TABSTOP,TravelApply);
        areaLabel=Control(L"STATIC",L"Khu",0);
        areaInput=Control(L"EDIT",L"1",WS_TABSTOP|ES_NUMBER|ES_CENTER,AreaInput,WS_EX_CLIENTEDGE);
        SendMessageW(areaInput,EM_SETLIMITTEXT,2,0);
        areaApply=Control(L"BUTTON",L"Đổi khu tất cả",WS_TABSTOP,AreaApply);
        ecoSelect=Control(L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,EcoMode);
        for(auto text:{L"Bình thường",L"Treo ≤15 FPS",L"Treo ≤10 FPS",L"VPS · Hình 1 FPS",L"VPS · Ẩn hình khi treo",L"VPS Max · 30 nhịp"})SendMessageW(ecoSelect,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text));
        SendMessageW(ecoSelect,CB_SETCURSEL,ecoMode==15?1:ecoMode==10?2:ecoMode==1?3:ecoMode==2?4:ecoMode==3?5:0,0);
        inventoryButton=Control(L"BUTTON",L"Hành trang",WS_TABSTOP,InventoryView);
        edit = Control(L"BUTTON",L"Sửa card",WS_TABSTOP,EditCard);
        dismiss = Control(L"BUTTON",L"Đóng bảng",WS_TABSTOP,HidePanel);
        editorTitle = Control(L"STATIC",L"THÊM TÀI KHOẢN",0);
        cardsLabel = Control(L"STATIC", L"TÀI KHOẢN ĐÃ LƯU", 0);
        cards = Control(L"LISTBOX", L"", WS_TABSTOP | WS_HSCROLL | LBS_MULTICOLUMN | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT, Cards, WS_EX_CLIENTEDGE);
        SetWindowSubclass(cards, CardListProc, 1, reinterpret_cast<DWORD_PTR>(this));
        SendMessageW(cards, LB_SETITEMHEIGHT, 0, D(58));
        remove = Control(L"BUTTON", L"Xóa card", WS_TABSTOP, DeleteCard);
        open = Control(L"BUTTON", L"Mở đăng ký && điền", WS_TABSTOP, OpenRegister);
        game = Control(L"BUTTON", L"Mở game && đăng nhập", WS_TABSTOP, OpenGame);
        EnableWindow(game, FALSE);
        webTitle = Control(L"STATIC", L"BÁT HOANG LỤC · bathoangluc.online", 0);
        webHint = Control(L"STATIC", L"Mở game từ card hoặc điền form đăng ký cho tài khoản đang nhập.", 0);
        status = Control(L"STATIC", L"Đang khởi động trình duyệt…", 0);
        EnableWindow(open, FALSE);
        try { accounts = bhl::Load(folder / L"accounts.bin"); }
        catch (const std::exception& e) {
            readOnly = true; EnableWindow(save, FALSE);
            auto text = L"Không mở được kho tài khoản. Ứng dụng giữ nguyên tệp và khóa lưu để tránh ghi đè.\n\n" + bhl::ErrorText(e);
            if (!Smoke()) MessageBoxW(window, text.c_str(), L"Kho tài khoản chưa sẵn sàng", MB_OK | MB_ICONWARNING);
        }
        RefreshCards(); Resize();
        } else {
            status = Control(L"STATIC",L"Đang khởi động cửa sổ game riêng…",0);
            if(requestPanel){areaInput=Control(L"EDIT",L"18",WS_TABSTOP|ES_NUMBER|ES_CENTER,AreaInput,WS_EX_CLIENTEDGE);SendMessageW(areaInput,EM_SETLIMITTEXT,2,0);
                areaApply=Control(L"BUTTON",L"Chọn khu trong game",WS_TABSTOP,AreaApply);}
            try {
                if(fixtureOnly)accounts={{startupLoginCard,L"",L"LocalFixture_123!"}};
                else accounts = bhl::Load(folder / L"accounts.bin");
            }
            catch (const std::exception& e) { openingGame = true; Complete(bhl::ErrorText(e)); return; }
            Resize();
        }
        if (!updateSmokeReport.empty()) { PostMessageW(window,WM_COMMAND,CheckUpdates,reinterpret_cast<LPARAM>(checkUpdates)); return; }
        auto browserFolder = !graphicsSmokeReport.empty() ? bhl::GameDataFolder(folder,L"graphics_fixture") : gameOnly ? bhl::GameDataFolder(folder,startupLoginCard) : folder / L"WebProfile";
        auto browserOptions=Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
        if(softwareRenderer)browserOptions->put_AdditionalBrowserArguments(L"--use-angle=d3d11-warp --disable-gpu-compositing");
        HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, browserFolder.c_str(), browserOptions.Get(),
            Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (closing) return S_OK;
                if (FAILED(result) || !env) { Complete(L"Không khởi động được WebView2. Hãy cài Microsoft Edge WebView2 Runtime."); return S_OK; }
                environment = env;
                HRESULT create = environment->CreateCoreWebView2Controller(window,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([this](HRESULT error, ICoreWebView2Controller* ctrl) -> HRESULT {
                        if (closing) return S_OK;
                        if (FAILED(error) || !ctrl) { Complete(L"Không tạo được cửa sổ trình duyệt WebView2."); return S_OK; }
                        controller = ctrl; controller->get_CoreWebView2(&web); if (!web) return E_FAIL;
                        if(gameOnly)EcoMemory(false);
                        web->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([this](ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs* args)->HRESULT{StoreInventory(args);return S_OK;}).Get(),&inventoryMessage);
                        web->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([this](ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs* args)->HRESULT{
                            if(closing||!gameOnly)return S_OK;
                            LPWSTR source{},raw{};args->get_Source(&source);args->TryGetWebMessageAsString(&raw);
                            std::wstring uri=source?source:L"",message=raw?raw:L"";CoTaskMemFree(source);CoTaskMemFree(raw);
                            if(!uri.starts_with(L"https://bathoangluc.online/play/")&&!(fixtureOnly&&uri==L"about:blank"))return S_OK;
                            if(bossEnabled&&message.starts_with(L"BHL_BOSS_BOARD|")){
                                const auto prefix=L"BHL_BOSS_BOARD|"+std::to_wstring(bossGeneration)+L"|"+std::to_wstring(bossMap)+L"|";
                                if(message.starts_with(prefix))ReportBossMask(message.c_str()+prefix.size());
                                return S_OK;
                            }
                            if(message.starts_with(L"BHL_BOSS_PATH|")){ReportBossPath(message);return S_OK;}
                            if(message==L"BHL_PRESET|OK")Status(L"Đã áp dụng cài đặt cho nhân vật.");
                            else if(message.starts_with(L"BHL_PRESET|ERROR|"))Status(L"Cài đặt nhân vật: "+message.substr(17));
                            if(message.starts_with(L"BHL_FPS|")){
                                unsigned mode{};int rate{};wchar_t tail{};
                                if(swscanf_s(message.c_str(),L"BHL_FPS|%u|%d%c",&mode,&rate,&tail,1u)==2&&mode==ecoMode&&rate>=-2&&rate<=1000)
                                    SendEcoRate(mode,rate);
                            }
                            if(message==L"BHL_ECO|LOW")EcoMemory(true);else if(message==L"BHL_ECO|NORMAL")EcoMemory(false);
                            return S_OK;
                        }).Get(),&ecoMessage);
                        ComPtr<ICoreWebView2_8> audio;
                        if (FAILED(web.As(&audio)) || FAILED(audio->put_IsMuted(TRUE)) || !BrowserMuted()) {
                            Complete(L"Không đặt được trình duyệt ở trạng thái tắt tiếng. Hãy cập nhật Microsoft Edge WebView2 Runtime.");
                            return S_OK;
                        }
                        web->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([this](ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs* args)->HRESULT {
                            if(closing||!openingGame||!graphicsPreparing)return S_OK;
                            LPWSTR source{},raw{};args->get_Source(&source);args->TryGetWebMessageAsString(&raw);
                            std::wstring uri=source?source:L"",message=raw?raw:L"";CoTaskMemFree(source);CoTaskMemFree(raw);
                            auto prefix=L"BHL_GRAPHICS|"+std::to_wstring(generation)+L"|";
                            // accountLoginStatus confirms on the origin's homepage before game launch.
                            if((uri!=L"https://bathoangluc.online/" && !uri.starts_with(L"https://bathoangluc.online/tai-khoan.html"))||!message.starts_with(prefix))return S_OK;
                            graphicsPreparing=false;
                            if(message.substr(prefix.size())!=L"OK"){Complete(L"Không áp dụng được đồ họa: "+message.substr(prefix.size()));return S_OK;}
                            graphicsApplied=true;Status(L"Đã lưu cài đặt cho tài khoản. Đang tải game…");
                            if(!graphicsSmokeReport.empty()){Complete(L"Đã ghi và đọc lại cài đặt; không gửi đăng nhập.",true);return S_OK;}
                            if(FAILED(web->Navigate(bhl::GameUrl)))Complete(L"Không mở được game sau khi lưu setting.");
                            return S_OK;
                        }).Get(),&graphicsMessage);
                        ComPtr<ICoreWebView2Settings> settings; web->get_Settings(&settings);
                        ComPtr<ICoreWebView2Settings4> settings4;
                        if (settings && SUCCEEDED(settings.As(&settings4))) {
                            settings4->put_IsPasswordAutosaveEnabled(FALSE); settings4->put_IsGeneralAutofillEnabled(FALSE);
                        }
                        web->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([this](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                            if(areaActive)FinishArea(bhl::AreaResult::NotWorld);
                            if(gameOnly&&hostWindow){
                                SendEcoRate(ecoMode,-1);
                                NotifyInventoryChanged(false);
                            }
                            if (!busy || closing) return S_OK;
                            LPWSTR uri{}; args->get_Uri(&uri);
                            std::wstring address = uri ? uri : L""; CoTaskMemFree(uri);
                            if (openingGame) {
                                bool allowed = address == L"https://bathoangluc.online/" ||
                                    address.starts_with(L"https://bathoangluc.online/tai-khoan.html") || address.starts_with(L"https://bathoangluc.online/play/");
                                if (!allowed) { Complete(L"Luồng đăng nhập chuyển sang trang khác; hãy kiểm tra bằng tay."); return S_OK; }
                                args->get_NavigationId(&navigation); return S_OK;
                            }
                            if (!address.starts_with(L"https://bathoangluc.online/tai-khoan.html")) {
                                Complete(L"Trang đã chuyển hướng. Chưa điền thông tin; hãy mở lại mục Đăng ký."); return S_OK;
                            }
                            args->get_NavigationId(&navigation); return S_OK;
                        }).Get(), &navStart);
                        web->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([this](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                            if(gameOnly){SetEcoMode(ecoMode);ConfigureBossSocket();}
                            if(!graphicsSmokeReport.empty()) {
                                BOOL success{};args->get_IsSuccess(&success);
                                if(!success){Complete(L"Không tải được trang chuẩn bị setting.");return S_OK;}
                                if(!graphicsPreparing&&!graphicsApplied){openingGame=true;busy=true;++generation;SetTimer(window,1,60000,nullptr);PrepareGraphics();}
                                return S_OK;
                            }
                            if(fixtureOnly)return S_OK;
                            UINT64 id{}; args->get_NavigationId(&id);
                            if (!busy || closing || id != navigation) return S_OK;
                            BOOL success{}; args->get_IsSuccess(&success);
                            if (openingGame) {
                                if (!success) { Complete(L"Không tải được trang đăng nhập hoặc game. Hãy kiểm tra kết nối."); return S_OK; }
                                LPWSTR raw{}; web->get_Source(&raw); std::wstring source = raw ? raw : L""; CoTaskMemFree(raw);
                                if (websiteAuthenticated && source.starts_with(L"https://bathoangluc.online/play/")) {
                                    gamePage = true; Status(L"Game đang khởi động cho " + pending->name + L"…");
                                } else if (!websiteAuthenticated && source.starts_with(L"https://bathoangluc.online/tai-khoan.html")) SubmitLogin();
                                SetTimer(window,2,400,nullptr); return S_OK;
                            }
                            if (!success) Complete(L"Trang chưa tải thành công. Kiểm tra kết nối rồi bấm mở lại."); else Fill();
                            return S_OK;
                        }).Get(), &navDone);
                        web->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>([this](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs*) -> HRESULT {
                            if(areaActive)FinishArea(bhl::AreaResult::BrowserError);
                            if (!closing) { Complete(L"Tiến trình trình duyệt đã dừng. Hãy đóng và mở lại ứng dụng."); EnableWindow(open, FALSE); }
                            return S_OK;
                        }).Get(), &failed);
                        web->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([this](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                            args->put_Handled(TRUE); Status(L"Liên kết mở cửa sổ mới chưa được mở. Dùng trang đăng ký trong ứng dụng."); return S_OK;
                        }).Get(), &popup);
                        if(gameOnly){
                            auto source=FillSource(112)+L"\n"+FillSource(114)+L"\n"+FillSource(104)+L"\n"+FillSource(115)+L"\n"+FillSource(116)+L"\n"+FillSource(119)+L"\n"+FillSource(117)+L"\n"+(ecoReportDir.empty()?L"":FillSource(105))+L"\n"+EcoSource()+L"\n"+FillSource(118)+L"\n"+FillSource(108)+L"\n"+FillSource(111)
                                +L"\nBhlCharacterPreset.install("+bhl::JsString(startupLoginCard)+L");";
                            auto hr=web->AddScriptToExecuteOnDocumentCreated(source.c_str(),Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([this](HRESULT error,LPCWSTR)->HRESULT{
                                if(closing)return S_OK;
                                if(FAILED(error)){Complete(L"Không cài được cầu nối request game.");return S_OK;}
                                if(hostWindow)PostMessageW(GetAncestor(hostWindow,GA_ROOT),AreaCapabilityMessage,reinterpret_cast<WPARAM>(hostWindow),8);
                                if(hostWindow)PostMessageW(GetAncestor(hostWindow,GA_ROOT),BossCapabilityMessage,reinterpret_cast<WPARAM>(hostWindow),4);
                                if(hostWindow)PostMessageW(GetAncestor(hostWindow,GA_ROOT),InventoryCapabilityMessage,reinterpret_cast<WPARAM>(hostWindow),1);
                                if(hostWindow)PostMessageW(GetAncestor(hostWindow,GA_ROOT),EcoCapabilityMessage,reinterpret_cast<WPARAM>(hostWindow),0);
                                if(!ecoReportDir.empty())SetTimer(window,7,5000,nullptr);
                                StartBrowserContent();return S_OK;
                            }).Get());
                            if(FAILED(hr))Complete(L"Không chuẩn bị được kết nối request.");
                        }else{
                            if(hostWindow)PostMessageW(GetAncestor(hostWindow,GA_ROOT),AreaCapabilityMessage,reinterpret_cast<WPARAM>(hostWindow),6);
                            StartBrowserContent();
                        }
                        return S_OK;
                    }).Get());
                if (FAILED(create)) Complete(L"Không tạo được WebView2 controller.");
                return S_OK;
            }).Get());
        if (FAILED(hr)) Complete(L"Không tải được WebView2. Hãy cài Microsoft Edge WebView2 Runtime.");
    }
    void StartBrowserContent() {
                        if(!graphicsSmokeReport.empty()){Resize();web->Navigate(bhl::LoginUrl);}
                        else if(fixtureOnly){Resize();if(inventoryFixture)StartInventoryFixture();else StartFixturePage();}
                        else if(!inventorySmokeReport.empty()){Resize();StartInventorySmoke();}
                        else if(!restartSmokeReport.empty()&&!restartResumed){Resize();StartRestartSmoke();}
                        else if(!hostSmokeReport.empty() || !areaSmokeReport.empty()){Resize();StartHostSmoke();}
                        else if (Smoke()) {
                            web->AddWebResourceRequestedFilter(L"https://bathoangluc.online/api/account/register*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
                            web->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>([this](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                                ComPtr<ICoreWebView2WebResourceRequest> req; args->get_Request(&req);
                                LPWSTR method{}; if (req) req->get_Method(&method);
                                if (method && wcscmp(method, L"POST") == 0) {
                                    ++smokeRegistrationRequests;
                                    ComPtr<ICoreWebView2WebResourceResponse> response;
                                    environment->CreateWebResourceResponse(nullptr, 403, L"Smoke test blocks registration", L"Content-Type: text/plain", &response);
                                    args->put_Response(response.Get());
                                }
                                CoTaskMemFree(method); return S_OK;
                            }).Get(), &request);
                            WriteEditor({L"formcheck_user", L"", L"LocalCheck_123!"}); EnableWindow(open, TRUE); Resize(); Open();
                        } else if (!startupCards.empty()) {
                            for(const auto& card:startupCards){
                                auto found=std::find_if(accounts.begin(),accounts.end(),[&](const auto& a){return _wcsicmp(a.name.c_str(),card.c_str())==0;});
                                if(found==accounts.end()){Status(L"Không tìm thấy card: "+card);continue;}
                                selected=static_cast<int>(found-accounts.begin());StartGame();
                            }
                        } else if (!startupLoginCard.empty()) {
                            auto found = std::find_if(accounts.begin(),accounts.end(),[this](const auto& a) { return _wcsicmp(a.name.c_str(),startupLoginCard.c_str()) == 0; });
                            if (found == accounts.end()) { openingGame = true; Complete(L"Không tìm thấy card được chỉ định trong kho tài khoản."); }
                            else {
                                selected = static_cast<int>(found - accounts.begin());
                                if (!gameOnly) { WriteEditor(*found); RefreshCards(); }
                                else {
                                    auto chosen = *found;
                                    for (auto& a : accounts) bhl::Clear(a.password);
                                    accounts.clear(); accounts.push_back(std::move(chosen)); selected = 0;
                                }
                                Resize(); StartGame();
                            }
                        } else {
                            web->NavigateToString(L"<!doctype html><html lang='vi'><meta charset='utf-8'><style>body{font:16px Segoe UI;margin:60px;background:#fff;color:#24354c}h1{font-size:28px}p{line-height:1.8}</style><h1>Bát Hoang Manager 1.11.22</h1><p>Bấm <b>Vào game</b> trên mỗi card để mở một cửa sổ riêng và đăng nhập bằng thông tin đã lưu.<br>Các game đang mở vẫn giữ nguyên. Bấm lại card sẽ đưa cửa sổ của card đó lên trước.</p><p>Hoặc nhập thông tin bên trái rồi bấm <b>Mở đăng ký &amp; điền</b>.<br>Bạn tự kiểm tra, chọn đồng ý và bấm tạo tài khoản.</p></html>");
                            EnableWindow(open, TRUE);
                            Status(readOnly ? L"Kho đang ở chế độ chỉ đọc. Có thể nhập thông tin để điền form." : L"Sẵn sàng. Lưu card chỉ lưu trên máy; mở đăng ký sẽ điền form trên website."); Resize();
                        }

    }
    void Close() {
        if(updateWork)updateWork->cancelled=true;
        KillTimer(window,11);
        if(areaActive)FinishArea(bhl::AreaResult::Cancelled);
        closing = true; ++generation; for(UINT_PTR timer:{1,2,3,4,5,6})KillTimer(window,timer);
        if(!gameOnly)for(auto& g:gameProcesses)if(g.child&&IsWindow(g.child))PostMessageW(g.child,WM_CLOSE,0,0);
        if (pending) bhl::Clear(pending->password); pending.reset();
        if (controller) controller->Close(); web.Reset(); controller.Reset(); environment.Reset();
        for (auto& a : accounts) bhl::Clear(a.password);
        SetWindowTextW(password, L""); SetWindowTextW(confirm, L"");
    }
    ~App() {
        if(updateWork)updateWork->cancelled=true;
        if(updateFuture.valid())updateFuture.wait();
        for (auto& process : gameProcesses) if (process.handle) CloseHandle(process.handle);
        for (auto f : {font, bold, heading}) if (f) DeleteObject(f);
    }
};

LRESULT CALLBACK CardListProc(HWND list,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data) {
    auto app = reinterpret_cast<App*>(data);
    if (message == WM_MOUSEWHEEL) {
        int delta = GET_WHEEL_DELTA_WPARAM(w);
        SendMessageW(list,WM_HSCROLL,delta < 0 ? SB_LINERIGHT : SB_LINELEFT,0); return 0;
    }
    if (message == WM_LBUTTONUP && app && !app->busy) {
        auto hit = static_cast<DWORD>(SendMessageW(list,LB_ITEMFROMPOINT,0,l));
        if (HIWORD(hit) == 0 && LOWORD(hit) < app->accounts.size()) {
            RECT r{}; SendMessageW(list,LB_GETITEMRECT,LOWORD(hit),reinterpret_cast<LPARAM>(&r));
            int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
            if (x >= r.right - app->D(92) && x <= r.right - app->D(8) && y >= r.top + app->D(9) && y <= r.top + app->D(35)) {
                SendMessageW(list,LB_SETCURSEL,LOWORD(hit),0); app->SelectCard(); app->StartGame(); return 0;
            }
        }
    }
    return DefSubclassProc(list,message,w,l);
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    auto app = reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        app = static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        app->window = window; SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    }
    if (!app) return DefWindowProcW(window, message, w, l);
    try {
        switch (message) {
        case WM_CREATE: app->Create(); return 0;
        case WM_SIZE: app->Resize();return 0;
        case WM_DPICHANGED: {
            app->dpi = HIWORD(w); app->Fonts(); auto r = reinterpret_cast<RECT*>(l);
            if(app->hostWindow){app->Resize();return 0;}
            SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE); app->Resize(); return 0;
        }
        case WM_GETMINMAXINFO: {
            auto info = reinterpret_cast<MINMAXINFO*>(l); info->ptMinTrackSize = app->gameOnly ? POINT{app->D(640),app->D(480)} : POINT{app->D(860),app->D(640)}; return 0;
        }
        case WM_COMMAND:
            if(app->gameOnly&&app->requestPanel){
                if(LOWORD(w)==AreaApply){auto target=bhl::ParseArea(app->Text(app->areaInput));if(target){app->panelTargets.push_back(target);app->DispatchPanelTarget();}else app->Status(L"Nhập khu 1–50.");return 0;}
            }
            if (app->gameOnly) break;
            if(LOWORD(w)>=1000){
                size_t index=(LOWORD(w)-1000)/3;
                if(index<app->gameProcesses.size()){
                    auto& g=app->gameProcesses[index];
                    if(g.active&&!g.stopping&&g.fragmentButton&&reinterpret_cast<HWND>(l)==g.fragmentButton){app->ToggleFragments(g);return 0;}
                    if((LOWORD(w)-1000)%3==1 && reinterpret_cast<HWND>(l)==g.closeButton)app->CloseGame(index);
                    else if(reinterpret_cast<HWND>(l)==g.focusButton){app->focusedGame=app->focusedGame==static_cast<int>(index)?-1:static_cast<int>(index);app->autoGridGame=-1;app->Resize();if(g.child)PostMessageW(g.child,GameFocusMessage,0,0);}
                }return 0;
            }
            switch (LOWORD(w)) {
            case CheckUpdates:app->CheckForUpdates();break;
            case InventoryView:app->ShowInventory();break;
            case SaveCard: app->Save(); break; case NewCard: app->New(); break; case DeleteCard: app->Delete(); break;
            case OpenRegister: app->Open(); break; case OpenGame: app->StartGame(); break;
            case EditCard: app->EditSelected(); break; case HidePanel: app->ClosePanel(); break;
            case AreaApply:app->BeginAreaBatch();break;
            case TravelApply:app->TravelAll();break;
            case BossName:if(HIWORD(w)==CBN_SELCHANGE)app->SelectBossName();break;
            case BossMap:if(HIWORD(w)==CBN_SELCHANGE)app->SelectBossMap();break;
            case BossPathToggle:
            case BossToggle:app->ToggleBossWatch();break;
            case MapAdd:case MapEdit:app->BeginMapLookup(LOWORD(w)==MapEdit);break;
            case MapDelete:app->DeleteSavedMap();break;
            case MapSelect:if(HIWORD(w)==CBN_SELCHANGE)app->PickSavedMap();break;
            case EcoMode:if(HIWORD(w)==CBN_SELCHANGE){auto index=SendMessageW(app->ecoSelect,CB_GETCURSEL,0,0);app->SetEcoMode(index==1?15:index==2?10:index==3?1:index==4?2:index==5?3:0,true);}break;
            case AccountsView:if(app->inventoryVisible){app->inventoryVisible=false;app->browserShown=false;}app->gamesVisible=false;app->Resize();break;
            case GamesView:case GridView:app->gamesVisible=true;app->focusedGame=-1;app->autoGridGame=-1;app->Resize();break;
            case Cards: if (HIWORD(w) == LBN_SELCHANGE) app->SelectCard(); else if (HIWORD(w) == LBN_DBLCLK) { app->SelectCard(); app->StartGame(); } break;
            } return 0;
        case WM_DRAWITEM: if (w == Cards) { app->DrawCard(*reinterpret_cast<DRAWITEMSTRUCT*>(l)); return TRUE; } break;
        case WM_MEASUREITEM: reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight = app->D(58); return TRUE;
        case WM_CTLCOLORSTATIC: SetBkMode(reinterpret_cast<HDC>(w),TRANSPARENT); SetTextColor(reinterpret_cast<HDC>(w),RGB(32,48,69)); return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        case WM_TIMER:
            if(w==12&&!app->restartSmokeReport.empty()){std::ofstream(app->restartSmokeReport)<<"{\"passed\":false,\"error\":\"Restart fixture timed out\"}";PostMessageW(window,WM_CLOSE,0,0);}
            else if (w == 11) app->PollUpdateCheck();
            else if (w == 1 && app->busy) app->Complete(app->openingGame ? L"Hết thời gian chờ. Chưa xác nhận vào game; hãy kiểm tra màn hình và thông tin tài khoản." : L"Trang phản hồi quá lâu. Chưa xác nhận điền form; hãy kiểm tra rồi thử lại.");
            else if (w == 2) app->PollLogin();
            else if(w==9)app->UpdateInventoryView();
            else if(w==10)app->PollInventorySmoke();
            else if (w == 3) app->PollGames();
            else if (w == 4) app->PollFixturePage();
            else if (w == 6)app->PollArea();
            else if (w == 7)app->WriteEcoReport();
            else if (w == 5 && app->hostWindow && !IsWindow(app->hostWindow))PostMessageW(window,WM_CLOSE,0,0);
            return 0;
        case InventoryReadMessage:if(app->gameOnly&&app->hostWindow&&reinterpret_cast<HWND>(w)==GetAncestor(app->hostWindow,GA_ROOT))app->ReadInventory(static_cast<unsigned>(l));return 0;
        case InventoryChangedMessage:if(!app->gameOnly)app->InventoryChanged(reinterpret_cast<HWND>(w),l!=0);return 0;
        case InventoryCapabilityMessage:for(auto& g:app->gameProcesses)if(g.panel==reinterpret_cast<HWND>(w))g.inventoryCapable=l==1;return 0;
        case InventoryFixtureDeltaMessage:
            if(app->inventoryFixture&&app->web&&w<=2)
                app->web->ExecuteScript((L"fixtureInventoryAction("+std::to_wstring(w)+L")").c_str(),nullptr);
            return 0;
        case GameReadyMessage:if(!app->gameOnly)app->GameNotice(reinterpret_cast<HWND>(w),l!=0);return 0;
        case FixtureTickMessage:if(!app->gameOnly&&(!app->hostSmokeReport.empty()||!app->areaSmokeReport.empty()||!app->restartSmokeReport.empty()))app->GameNotice(reinterpret_cast<HWND>(w),false,static_cast<unsigned>(l));return 0;
        case WM_COPYDATA:
            if(!app->gameOnly&&l&&reinterpret_cast<const COPYDATASTRUCT*>(l)->dwData==App::BossBoardTag)
                return app->AcceptBossBoard(reinterpret_cast<HWND>(w),reinterpret_cast<const COPYDATASTRUCT*>(l));
            if(!app->gameOnly)return app->AcceptMapLookup(reinterpret_cast<HWND>(w),reinterpret_cast<const COPYDATASTRUCT*>(l));
            if(app->gameOnly&&app->hostWindow&&reinterpret_cast<HWND>(w)==GetAncestor(app->hostWindow,GA_ROOT))
                return app->ReceiveTravelName(reinterpret_cast<const COPYDATASTRUCT*>(l));
            return FALSE;
        case BossCapabilityMessage:
            for(auto& g:app->gameProcesses)if(g.active&&g.panel==reinterpret_cast<HWND>(w)){g.bossCapable=l==4;if(!g.bossCapable&&g.child)PostMessageW(g.child,BossModeMessage,reinterpret_cast<WPARAM>(app->window),(l==2||l==3)?static_cast<LPARAM>(static_cast<UINT_PTR>(app->bossGeneration)<<32):0);app->SyncBossMode(g);break;}
            return 0;
        case BossModeMessage:
            if(app->gameOnly&&app->hostWindow&&reinterpret_cast<HWND>(w)==GetAncestor(app->hostWindow,GA_ROOT))
                app->SetChildBossMode(static_cast<UINT_PTR>(l));
            return 0;
        case BossPathModeMessage:
            if(app->gameOnly&&app->hostWindow&&reinterpret_cast<HWND>(w)==GetAncestor(app->hostWindow,GA_ROOT))
                app->SetChildBossPathMode(static_cast<UINT_PTR>(l));
            return 0;
        case BossTargetMessage:
            if(app->gameOnly&&app->hostWindow&&reinterpret_cast<HWND>(w)==GetAncestor(app->hostWindow,GA_ROOT)&&
               app->bossEnabled&&static_cast<unsigned>(static_cast<UINT_PTR>(l)>>32)==app->bossGeneration)
                app->FollowBoss(static_cast<unsigned>(l));
            return 0;
        case BossNoticeMessage:app->BossNotice(reinterpret_cast<HWND>(w),static_cast<UINT_PTR>(l));return 0;
        case TravelRequestMessage:if(app->gameOnly&&app->hostWindow&&reinterpret_cast<HWND>(w)==GetAncestor(app->hostWindow,GA_ROOT))app->TravelInGame(l);return 0;
        case TravelReplyMessage:if(!app->gameOnly)app->TravelReply(reinterpret_cast<HWND>(w),l);return 0;
        case AreaRequestMessage:if(app->gameOnly)app->BeginArea(static_cast<unsigned>(w),static_cast<unsigned>(l));return 0;
        case AreaReplyMessage:if(!app->gameOnly)app->AreaReply(reinterpret_cast<HWND>(w),static_cast<unsigned>(static_cast<UINT_PTR>(l)>>16),static_cast<bhl::AreaResult>(static_cast<unsigned>(l)&65535));return 0;
        case AreaCapabilityMessage:for(auto& g:app->gameProcesses)if(g.panel==reinterpret_cast<HWND>(w)){g.areaCapable=l==6||l==7||l==8;g.travelCapable=l==7||l==8;g.travelNames=l==8;}return 0;
        case FixtureAreaMessage:if(!app->areaSmokeReport.empty())for(auto& g:app->gameProcesses)if(g.panel==reinterpret_cast<HWND>(w)) {g.fixtureArea=static_cast<unsigned>(l)&255;g.fixtureRequests=static_cast<unsigned>(l)>>8;}return 0;
        case GameFocusMessage:if(app->controller)app->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);return 0;
        case EcoRateMessage:{
            const unsigned mode=HIWORD(l);
            const int rate=static_cast<int>(LOWORD(l))-2;
            if(mode!=app->ecoMode||rate>1000) return 0;
            for(auto& g:app->gameProcesses)if(g.active&&g.panel==reinterpret_cast<HWND>(w)){
                auto label=!mode?L"":rate<0?L" · chờ FPS":L" · "+std::to_wstring(rate)+L" FPS";
                if(g.ecoRate!=label){g.ecoRate=label;app->RefreshGameLabel(g);}break;
            }
            return 0;
        }
        case EcoModeMessage:if(app->gameOnly)app->SetEcoMode(static_cast<unsigned>(w));return 0;
        case EcoCapabilityMessage:for(auto& g:app->gameProcesses)if(g.panel==reinterpret_cast<HWND>(w)){
            g.ecoCapable=true;
            if(g.child)PostMessageW(g.child,EcoModeMessage,app->ecoMode,0);
        }return 0;
        case GameVisibilityMessage:if(app->gameOnly&&app->controller){app->controller->put_IsVisible(w!=0);if(w)app->Resize();}return 0;
        case WM_CLOSE: app->Close(); DestroyWindow(window); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        }
    } catch (const std::exception& e) {
        if (app->status) app->Status(bhl::ErrorText(e)); else MessageBoxW(window,bhl::ErrorText(e).c_str(),L"Bát Hoang Manager",MB_OK|MB_ICONERROR);
        if (message == WM_CREATE) return -1;
    }
    return DefWindowProcW(window, message, w, l);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    {int n{};auto args=CommandLineToArgvW(GetCommandLineW(),&n);
        if(args&&n>1&&wcscmp(args[1],L"--finish-update")==0){
            try{auto result=update::FinishRestart(n,args);LocalFree(args);return result;}
            catch(const std::exception& e){LocalFree(args);MessageBoxW(nullptr,bhl::ErrorText(e).c_str(),L"Bát Hoang Manager — Khởi động lại",MB_OK|MB_ICONERROR);return 1;}
        }if(args)LocalFree(args);
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    int exitCode = 0;
    {
        App app;
        try {
            PWSTR local{};
            if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) throw std::runtime_error("Cannot locate LocalAppData.");
            app.folder = fs::path(local) / L"BatHoangManager"; CoTaskMemFree(local);
            int count{}; auto args = CommandLineToArgvW(GetCommandLineW(), &count);
            bool explicitData=false;
            std::wstring updateReadyEvent;
            for (int i = 1; i < count; ++i) {
                if (wcscmp(args[i], L"--restart-smoke") == 0 && i + 1 < count) app.restartSmokeReport=fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--restart-resumed-smoke")==0&&i+1<count){app.restartSmokeReport=fs::absolute(args[++i]);app.restartResumed=true;}
                else if(wcscmp(args[i],L"--restart-package")==0&&i+1<count)app.restartPackage=fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--restart-test-cache")==0&&i+1<count)app.restartCache=fs::absolute(args[++i]);
                else if (wcscmp(args[i], L"--update-smoke") == 0 && i + 1 < count) app.updateSmokeReport = fs::absolute(args[++i]);
                else if (wcscmp(args[i], L"--update-ready-event") == 0 && i + 1 < count) updateReadyEvent = args[++i];
                else if (wcscmp(args[i], L"--data-dir") == 0 && i + 1 < count){app.folder = fs::absolute(args[++i]);explicitData=true;}
                else if (wcscmp(args[i], L"--smoke-test") == 0 && i + 1 < count) app.smokeReport = fs::absolute(args[++i]);
                else if (wcscmp(args[i], L"--keep-open") == 0) app.keepSmokeOpen = true;
                else if ((wcscmp(args[i], L"--login-card") == 0 || wcscmp(args[i], L"--game-card") == 0) && i + 1 < count) { app.startupLoginCard = args[++i]; app.gameOnly = true; }
                else if (wcscmp(args[i], L"--login-report") == 0 && i + 1 < count) app.loginReport = fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--host-window")==0&&i+1<count){wchar_t* end{};auto value=wcstoull(args[++i],&end,10);if(!value||*end)throw std::runtime_error("Invalid host window.");app.hostWindow=reinterpret_cast<HWND>(static_cast<UINT_PTR>(value));}
                else if(wcscmp(args[i],L"--host-process")==0&&i+1<count)app.hostProcessId=wcstoul(args[++i],nullptr,10);
                else if(wcscmp(args[i],L"--request-panel")==0)app.requestPanel=true;
                else if(wcscmp(args[i],L"--eco-mode")==0&&i+1<count){std::wstring value=args[++i];if(value!=L"0"&&value!=L"1"&&value!=L"2"&&value!=L"3"&&value!=L"10"&&value!=L"15")throw std::runtime_error("Eco mode must be 0, 1, 2, 3, 10 or 15.");app.ecoMode=static_cast<unsigned>(wcstoul(value.c_str(),nullptr,10));app.ecoExplicit=true;}
                else if(wcscmp(args[i],L"--software-rendering")==0)app.softwareRenderer=true;
                else if(wcscmp(args[i],L"--eco-report-dir")==0&&i+1<count)app.ecoReportDir=fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--area-report")==0&&i+1<count)app.areaReport=fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--host-fixture")==0)app.fixtureOnly=true;
                else if(wcscmp(args[i],L"--area-fixture")==0)app.areaFixture=true;
                else if(wcscmp(args[i],L"--area-smoke")==0&&i+1<count)app.areaSmokeReport=fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--host-smoke")==0&&i+1<count)app.hostSmokeReport=fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--graphics-smoke")==0&&i+1<count)app.graphicsSmokeReport=fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--inventory-smoke")==0&&i+1<count)app.inventorySmokeReport=fs::absolute(args[++i]);
                else if(wcscmp(args[i],L"--inventory-fixture")==0)app.inventoryFixture=true;
                else if(wcscmp(args[i],L"--open-card")==0&&i+1<count)app.startupCards.emplace_back(args[++i]);
                else if(wcscmp(args[i],L"--session-report-dir")==0&&i+1<count)app.sessionReportDir=fs::absolute(args[++i]);
                else { LocalFree(args); throw std::runtime_error("Unknown option. Use --data-dir, --game-card, --login-report, --smoke-test or --keep-open."); }
            }
            LocalFree(args);
            if(!app.restartSmokeReport.empty()){
                if(!explicitData||app.gameOnly||app.Smoke()||!app.hostSmokeReport.empty()||!app.areaSmokeReport.empty()||!app.inventorySmokeReport.empty()||!app.graphicsSmokeReport.empty()||!app.updateSmokeReport.empty()||app.restartCache.empty())throw std::runtime_error("Restart smoke requires isolated data/cache and no other tests.");
                if(!app.restartResumed){if(fs::exists(app.folder)||!app.startupCards.empty()||app.restartPackage.empty())throw std::runtime_error("Restart smoke requires a new data directory and signed local package.");}
                else {std::ifstream marker(app.folder/L"restart-smoke.marker");std::string text;std::getline(marker,text);if(text!="BHL-RESTART-SMOKE-1")throw std::runtime_error("Missing local restart fixture marker.");}
                fs::create_directories(app.restartSmokeReport.parent_path());
            }else if(!app.restartCache.empty()||!app.restartPackage.empty()||app.restartResumed)throw std::runtime_error("Restart fixture options require --restart-smoke.");
            if(!app.updateSmokeReport.empty()) {
                if(!explicitData||app.gameOnly||!app.startupCards.empty()||app.Smoke()||!app.hostSmokeReport.empty()||!app.areaSmokeReport.empty()||!app.graphicsSmokeReport.empty()||!app.inventorySmokeReport.empty())
                    throw std::runtime_error("Update smoke requires isolated --data-dir and no game/account tests.");
                if(fs::exists(app.folder))throw std::runtime_error("Update smoke requires a new data directory.");
                fs::create_directories(app.updateSmokeReport.parent_path());
            }
            if((app.requestPanel||!app.areaReport.empty())&&!app.gameOnly)throw std::runtime_error("Request panel/report requires --game-card.");
            if(!app.areaReport.empty())fs::create_directories(app.areaReport.parent_path());
            if(!app.areaSmokeReport.empty()&&(!explicitData||app.gameOnly||!app.startupCards.empty()||app.Smoke()||!app.hostSmokeReport.empty()||!app.graphicsSmokeReport.empty()))throw std::runtime_error("Area smoke requires separate data directory and no real account tests.");
            if(app.areaFixture&&(!app.fixtureOnly||!app.hostWindow))throw std::runtime_error("Area fixture requires an embedded local fixture.");
            if(!app.areaSmokeReport.empty())fs::create_directories(app.areaSmokeReport.parent_path());
            if(!app.hostSmokeReport.empty()&&(!explicitData||app.gameOnly||!app.startupCards.empty()))throw std::runtime_error("Host smoke requires a separate --data-dir and no real cards.");
            if(!app.graphicsSmokeReport.empty()&&(!explicitData||app.gameOnly||!app.startupCards.empty()||app.Smoke()||!app.hostSmokeReport.empty()))throw std::runtime_error("Graphics smoke requires separate --data-dir and no account/login tests.");
            if(!app.graphicsSmokeReport.empty())fs::create_directories(app.graphicsSmokeReport.parent_path());
            if(app.fixtureOnly&&(!app.gameOnly||!app.hostWindow))throw std::runtime_error("Host fixture requires an embedded game.");
            if(!app.inventorySmokeReport.empty()&&(!explicitData||app.gameOnly||!app.startupCards.empty()||app.Smoke()||!app.hostSmokeReport.empty()||!app.areaSmokeReport.empty()||!app.graphicsSmokeReport.empty()))throw std::runtime_error("Inventory smoke requires isolated data and no real account tests.");
            if(!app.inventorySmokeReport.empty())fs::create_directories(app.inventorySmokeReport.parent_path());
            if(app.inventoryFixture&&(!app.fixtureOnly||!app.hostWindow))throw std::runtime_error("Inventory fixture requires embedded local fixture.");
            app.LoadFragmentPins();
            {std::ifstream in(app.folder/L"inventory-watch.txt");unsigned id{};if(in>>id&&id>0&&id<=2147483647)app.inventoryWatch=id;}
            if(app.gameOnly&&!app.startupCards.empty())throw std::runtime_error("Cannot combine game-card and open-card.");
            if(!app.hostSmokeReport.empty())fs::create_directories(app.hostSmokeReport.parent_path());
            if(!app.sessionReportDir.empty())fs::create_directories(app.sessionReportDir);
            if(app.hostWindow){
                DWORD pid{};GetWindowThreadProcessId(app.hostWindow,&pid);wchar_t klass[128]{};GetClassNameW(app.hostWindow,klass,128);
                if(!app.gameOnly||!IsWindow(app.hostWindow)||pid!=app.hostProcessId||wcscmp(klass,GameHostClass)!=0){CoUninitialize();return 0;}
            }
            if (app.keepSmokeOpen && !app.Smoke() && app.loginReport.empty()) throw std::runtime_error("--keep-open requires --smoke-test or --login-report.");
            if (!app.loginReport.empty() && app.startupLoginCard.empty()) throw std::runtime_error("--login-report requires --login-card ACCOUNT.");
            if (app.Smoke() && !app.startupLoginCard.empty()) throw std::runtime_error("Registration smoke test cannot be combined with login.");
            fs::create_directories(app.folder);
            if(!app.ecoReportDir.empty())fs::create_directories(app.ecoReportDir);
            if(!app.gameOnly&&!app.ecoExplicit){std::ifstream in(app.folder/L"eco-mode.txt");unsigned value{};if(in>>value&&(value==0||value==1||value==2||value==3||value==10||value==15))app.ecoMode=value;}
            auto className = app.gameOnly ? bhl::GameWindowClass(app.folder,app.startupLoginCard) : L"BatHoangManagerWindow";
            if (app.gameOnly) {
                if (auto existing = FindWindowW(className.c_str(),nullptr)) {
                    ShowWindow(existing,IsIconic(existing) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(existing);
                    CoUninitialize(); return 0;
                }
            }
            auto lockFolder = app.gameOnly ? bhl::GameDataFolder(app.folder,app.startupLoginCard) : app.folder;
            fs::create_directories(lockFolder);
            auto mutexFile = lockFolder / (app.gameOnly ? L"game.lock" : L"manager.lock");
            HANDLE lock = CreateFileW(mutexFile.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (lock == INVALID_HANDLE_VALUE) {
                if (app.gameOnly && GetLastError() == ERROR_SHARING_VIOLATION) { CoUninitialize(); return 0; }
                throw std::runtime_error("This data directory is in use or is not writable.");
            }
            INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES}; InitCommonControlsEx(&controls);
            WNDCLASSEXW hostClass{sizeof(hostClass)};hostClass.lpfnWndProc=DefWindowProcW;hostClass.hInstance=instance;hostClass.lpszClassName=GameHostClass;hostClass.hbrBackground=GetSysColorBrush(COLOR_WINDOW);RegisterClassExW(&hostClass);
            WNDCLASSEXW wc{sizeof(wc)}; wc.lpfnWndProc = WindowProc; wc.hInstance = instance; wc.lpszClassName = className.c_str();
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION); wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
            RegisterClassExW(&wc);
            auto windowTitle = app.gameOnly ? L"Bát Hoang Lục — " + app.startupLoginCard : L"Bát Hoang Manager 1.11.22";
            RECT hostBounds{};if(app.hostWindow)GetClientRect(app.hostWindow,&hostBounds);
            DWORD style=app.hostWindow ? WS_CHILD|WS_CLIPCHILDREN|WS_CLIPSIBLINGS : WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN;
            HWND window = CreateWindowExW(0,wc.lpszClassName,windowTitle.c_str(),style,
                app.hostWindow?0:CW_USEDEFAULT,app.hostWindow?0:CW_USEDEFAULT,app.hostWindow?std::max(1L,hostBounds.right):(app.gameOnly?800:1280),app.hostWindow?std::max(1L,hostBounds.bottom):(app.gameOnly?600:900),app.hostWindow,nullptr,instance,&app);
            if (!window) { CloseHandle(lock); throw std::runtime_error("Cannot create Manager window."); }
            ShowWindow(window,app.hostWindow ? SW_SHOWNA : app.Smoke() || !app.loginReport.empty() || !app.hostSmokeReport.empty() || !app.graphicsSmokeReport.empty() || !app.areaSmokeReport.empty() || !app.inventorySmokeReport.empty() || !app.updateSmokeReport.empty() || !app.restartSmokeReport.empty() ? SW_SHOWNOACTIVATE : show); UpdateWindow(window);
            if (!updateReadyEvent.empty() && !app.gameOnly) {
                HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, updateReadyEvent.c_str());
                if (ready) { SetEvent(ready); CloseHandle(ready); }
            }
            if(app.hostWindow)SetTimer(window,5,1000,nullptr);
            if(!app.restartSmokeReport.empty())SetTimer(window,12,45000,nullptr);
            MSG msg{};
            while (GetMessageW(&msg,nullptr,0,0) > 0) {
                if (app.gameOnly || !IsDialogMessageW(window,&msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
            }
            CloseHandle(lock);
        } catch (const std::exception& e) {
            MessageBoxW(nullptr,bhl::ErrorText(e).c_str(),L"Bát Hoang Manager",MB_OK|MB_ICONERROR); exitCode = 1;
        }
    }
    CoUninitialize(); return exitCode;
}



