# Bát Hoang Manager

Ứng dụng Windows x64 quản lý các phiên game độc lập trong cùng cửa sổ. Bản 1.11 thêm launcher tự cập nhật qua GitHub Releases.

Từ 1.11.1, góc trên bên phải hiển thị **Phiên bản** đang chạy và nút **Kiểm tra cập nhật**. Nút kiểm tra ngay trong app, có thông báo bản mới/đã mới nhất/lỗi kết nối. Phản hồi phải có chữ ký hợp lệ trước khi so sánh version. Kiểm tra không đóng game hoặc cài đè bản đang chạy; khi có bản mới, đóng Manager rồi mở lại qua launcher để cập nhật.

## Dùng trên máy/VPS

1. Tải ZIP `BatHoangManager-Setup-<version>.zip` trong [Releases](https://github.com/itzBaowy/WuxiaManager/releases/latest).
2. Giải nén vào một thư mục cố định. Giữ cả thư mục, gồm `BatHoangLauncher.exe`, `updater.ini` và `bundled/`.
3. Chạy `BatHoangLauncher.exe` hoặc tạo shortcut đến file này. VPS không GPU: chạy `VPS-Chay-khong-GPU.cmd` (`--vps` chọn software rendering và VPS Max).

Mỗi lần mở, launcher hiện bảng kiểm tra cập nhật, tải bản mới nếu có, xác minh chữ ký RSA3072/SHA256 và mở Manager. Không cần tải lại ZIP cho các bản cập nhật Manager tiếp theo. Kiểm tra chỉ diễn ra khi mở launcher; không có dịch vụ nền. Khi Manager đang chạy, launcher đưa cửa sổ đang mở lên và để việc cập nhật đến lần mở sau, giữ nguyên các phiên game.

Mất mạng, lỗi tải hoặc chữ ký/tệp sai: mở bản đã xác minh ở máy. Bản cập nhật thoát trước khi tạo xong cửa sổ chính: khôi phục bản trước, không thử lại phiên bản lỗi đó. Nếu bản mới treo khi khởi động, launcher báo lỗi và yêu cầu đóng cửa sổ đó; không mở chồng bản khác. Kiểm tra khởi động xác nhận cửa sổ Manager, không xác nhận đăng nhập/game/server.

Windows x64 + Microsoft Edge WebView2 Runtime vẫn là yêu cầu. Không kèm WebView2 Runtime. Nếu sao chép sang Windows user/máy khác, mật khẩu DPAPI từ máy cũ không giải mã được; thêm lại tài khoản trên máy mới.

## Dữ liệu

- Tài khoản/mật khẩu mã hóa, profile game và thiết lập: `%LOCALAPPDATA%\BatHoangManager` (giữ vị trí cũ).
- Các phiên bản và nhật ký cập nhật: `%LOCALAPPDATA%\BatHoangManagerUpdates`.
- Khóa ký phát hành: chỉ trên máy phát triển, mặc định `%LOCALAPPDATA%\BatHoangManagerPublisher\release-key.xml`. Sao lưu riêng tệp này. Không đưa lên GitHub/VPS hoặc gửi trong chat.

Launcher không sửa/xóa kho tài khoản. Phiên bản cũ được giữ trong `versions/`; chỉ xóa thủ công khi toàn bộ Manager/game đã đóng, và giữ phiên bản `current.txt` đang chỉ tới. Mỗi Windows user có cache riêng. Luôn mở cùng shortcut/thư mục launcher thay vì chạy EXE trong cache.

## Build và phát hành lần tiếp theo

Máy phát triển: Visual Studio 2022 Build Tools, C++ desktop x64, Windows SDK; PowerShell 7; Git for Windows + Git Credential Manager đã đăng nhập tài khoản có quyền ghi repo. Runtime VC++ liên kết tĩnh `/MT`, C++20. WebView2 SDK được pin `1.0.4370.26` và kiểm tra SHA256 trong `build.ps1`. Node 24.19.0 và jsdom 26.1.0 dùng cho kiểm thử JS.

```powershell
# Trong thư mục project đã sửa mã nguồn, dùng phiên bản mới chưa từng phát hành:
.\tools\Publish-Release.ps1 -Version 1.11.2
```

Lệnh đổi version, build, chạy kiểm tra native, ký bản cập nhật, tạo ZIP và tải lên một draft Release; chỉ công bố sau khi đủ bốn asset. Cần giữ nguyên khóa ký đã dùng cho launcher đầu tiên. Không tạo khóa mới mỗi lần build. Mã nguồn được commit/push riêng bằng Git; lệnh phát hành chỉ tải binary/assets, không tự commit các sửa đổi của bạn.

```powershell
# Build/test thủ công, không công bố:
.\build.ps1 -RunTests
npm ci
npm test

# Kiểm thử updater bằng chương trình giả; dùng thư mục test mới ngoài repo:
python .\tests\updater_integration.py --workspace C:\Temp\bhl-updater-check-1
```

Nguồn cập nhật: `https://github.com/itzBaowy/WuxiaManager/releases/latest/download`. Mỗi release gồm `release.manifest`, `release.sig`, `BatHoangManager.exe`, ZIP cài lần đầu. Manifest chỉ chứa version, URL payload cố định theo tag, kích thước, SHA256, phiên bản giao thức launcher và kênh stable. Không chứa tài khoản/token.

Khóa công khai được nhúng trong launcher (`src/launcher-public-key.blob`). HTTPS giữ xác minh chứng chỉ mặc định; không gửi cookie hay thông tin đăng nhập Windows. Chỉ test harness riêng cho phép HTTP tại `127.0.0.1`. Lưu phiên bản mới trong thư mục riêng, chuyển `current.txt` bằng thao tác đổi tên nguyên tử; không ghi đè EXE đang chạy. Không tự thay thế launcher: nếu sau này đổi giao thức/khóa tin cậy, cần phát hành bộ launcher mới một lần.

## Phạm vi game

Kế thừa tối ưu, mute và quản lý card từ 1.10.0; không sửa protocol hoặc logic game trong đợt cập nhật launcher. Các giới hạn tương thích game vẫn áp dụng: build `442b85214601` có frame/render hooks; preset PlayerPrefs/inventory chưa được xác minh cho build này. Chuyển khu/OCR kế thừa kiểm tra cũ trên 001/002; chưa kiểm thử lại game trong đợt này theo yêu cầu dừng kiểm tra của người dùng. Chưa chạy thực tế trên VPS.

Tài liệu API được dùng: [WinHTTP redirect/TLS options](https://learn.microsoft.com/en-us/windows/win32/winhttp/option-flags), [BCryptVerifySignature](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptverifysignature), [GitHub Releases API](https://docs.github.com/en/rest/releases/releases).
