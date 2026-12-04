#include "updater.h"
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <thread>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace {
constexpr UINT Progress = WM_APP + 1, Complete = WM_APP + 2;
struct Notice { std::wstring text; int percent; };
struct Ui {
    HWND window{}, label{}, bar{}, button{};
    HFONT font{};
    std::atomic_bool cancel{};
    std::thread worker;
    update::Options options;
    std::string error;
    int exitCode{};
};
std::wstring Utf8(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n); return w;
}
update::fs::path Local() {
    PWSTR p{}; if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) throw std::runtime_error("Cannot find LocalAppData.");
    update::fs::path root(p); CoTaskMemFree(p); return root;
}
update::Bytes PublicKey(HINSTANCE instance) {
    HRSRC resource = FindResourceW(instance, MAKEINTRESOURCEW(201), RT_RCDATA);
    auto loaded = resource ? LoadResource(instance, resource) : nullptr;
    auto data = loaded ? static_cast<const unsigned char*>(LockResource(loaded)) : nullptr;
    if (!data) throw std::runtime_error("Launcher update key is missing.");
    return update::Bytes(data, data + SizeofResource(instance, resource));
}
LRESULT CALLBACK Proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    auto ui = reinterpret_cast<Ui*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (m == WM_NCCREATE) { ui = static_cast<Ui*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams); SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(ui)); }
    if (!ui) return DefWindowProcW(w, m, wp, lp);
    switch (m) {
    case WM_CREATE: {
        ui->window = w;
        ui->font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        ui->label = CreateWindowW(L"STATIC", L"Đang kiểm tra bản cập nhật…", WS_VISIBLE | WS_CHILD, 24, 24, 480, 54, w, nullptr, nullptr, nullptr);
        ui->bar = CreateWindowW(PROGRESS_CLASSW, L"", WS_VISIBLE | WS_CHILD | PBS_MARQUEE, 24, 88, 480, 18, w, nullptr, nullptr, nullptr);
        ui->button = CreateWindowW(L"BUTTON", L"Hủy", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON, 414, 126, 90, 30, w, reinterpret_cast<HMENU>(1), nullptr, nullptr);
        SendMessageW(ui->label, WM_SETFONT, reinterpret_cast<WPARAM>(ui->font), TRUE);
        SendMessageW(ui->button, WM_SETFONT, reinterpret_cast<WPARAM>(ui->font), TRUE);
        SendMessageW(ui->bar, PBM_SETMARQUEE, TRUE, 30);
        ui->options.cancel = &ui->cancel;
        ui->options.progress = [ui](const std::wstring& text, int percent) {
            auto notice = std::make_unique<Notice>(Notice{text, percent});
            if (PostMessageW(ui->window, Progress, 0, reinterpret_cast<LPARAM>(notice.get()))) notice.release();
        };
        ui->worker = std::thread([ui] {
            try {
                auto r = update::Run(ui->options);
                std::ofstream log(ui->options.cache / L"launcher.log", std::ios::trunc);
                log << "outcome=" << r.outcome << "\nversion=" << r.version << "\nwarning=" << r.warning << '\n';
            } catch (const std::exception& e) { ui->error = e.what(); ui->exitCode = ui->cancel ? 2 : 1; }
            PostMessageW(ui->window, Complete, 0, 0);
        });
        return 0;
    }
    case Progress: {
        std::unique_ptr<Notice> n(reinterpret_cast<Notice*>(lp));
        SetWindowTextW(ui->label, n->text.c_str());
        auto style = GetWindowLongPtrW(ui->bar, GWL_STYLE);
        SetWindowLongPtrW(ui->bar, GWL_STYLE, n->percent < 0 ? style | PBS_MARQUEE : style & ~PBS_MARQUEE);
        SendMessageW(ui->bar, PBM_SETMARQUEE, n->percent < 0, 30);
        if (n->percent >= 0) SendMessageW(ui->bar, PBM_SETPOS, n->percent, 0);
        return 0;
    }
    case WM_COMMAND: if (LOWORD(wp) != 1) break; [[fallthrough]];
    case WM_CLOSE:
        ui->cancel = true; EnableWindow(ui->button, FALSE); SetWindowTextW(ui->label, L"Đang hủy…"); return 0;
    case Complete:
        ui->worker.join();
        if (!ui->error.empty() && !ui->cancel) MessageBoxW(w, (L"Không mở được Manager.\n\n" + Utf8(ui->error) + L"\n\nDữ liệu tài khoản được giữ nguyên.").c_str(), L"Bát Hoang Manager — Cập nhật", MB_ICONERROR);
        DestroyWindow(w); return 0;
    case WM_DESTROY: PostQuitMessage(ui->exitCode); return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    try {
        Ui ui;
        wchar_t exe[32768]{}; auto n = GetModuleFileNameW(nullptr, exe, 32768);
        if (!n || n >= 32768) throw std::runtime_error("Cannot find launcher folder.");
        ui.options.source = update::fs::path(exe).parent_path();
        auto root = Local();
        ui.options.cache = root / L"BatHoangManagerUpdates";
        ui.options.data = root / L"BatHoangManager";
        ui.options.publicKey = PublicKey(instance);
        int count{}; auto args = CommandLineToArgvW(GetCommandLineW(), &count);
        if (!args) throw std::runtime_error("Cannot read launch arguments.");
        bool vps = false;
        for (int i = 1; i < count; ++i) {
            std::wstring a(args[i]);
            if (a == L"--vps") vps = true;
            else if (a == L"--data-dir" && i + 1 < count) ui.options.data = update::fs::absolute(args[++i]);
            else if (a == L"--update-ready-event" || a == L"--game-card" || a == L"--login-card" || a == L"--host-window" || a == L"--host-process") {
                LocalFree(args); throw std::runtime_error("Run internal child options through Manager, not the launcher.");
            } else ui.options.arguments.push_back(a);
        }
        LocalFree(args);
        if (vps) { ui.options.arguments.push_back(L"--software-rendering"); ui.options.arguments.push_back(L"--eco-mode"); ui.options.arguments.push_back(L"3"); }
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_PROGRESS_CLASS}; InitCommonControlsEx(&controls);
        WNDCLASSW wc{}; wc.lpfnWndProc = Proc; wc.hInstance = instance; wc.lpszClassName = L"BatHoangUpdaterWindow";
        wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW); wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        RegisterClassW(&wc);
        RECT r{0, 0, 530, 180}; AdjustWindowRectEx(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0);
        int width = r.right - r.left, height = r.bottom - r.top;
        auto w = CreateWindowW(wc.lpszClassName, L"Bát Hoang Manager — Kiểm tra cập nhật", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
            (GetSystemMetrics(SM_CXSCREEN) - width) / 2, (GetSystemMetrics(SM_CYSCREEN) - height) / 2, width, height, nullptr, nullptr, instance, &ui);
        if (!w) throw std::runtime_error("Cannot create updater window.");
        ShowWindow(w, show); UpdateWindow(w); MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        if (ui.font) DeleteObject(ui.font);
        return static_cast<int>(msg.wParam);
    } catch (const std::exception& e) { MessageBoxW(nullptr, Utf8(e.what()).c_str(), L"Bát Hoang Launcher", MB_ICONERROR); return 1; }
}
