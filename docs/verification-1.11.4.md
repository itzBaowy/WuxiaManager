# Kiểm chứng 1.11.4 — 2026-12-06

Thay đổi: bỏ chặn hash game riêng cho đổi khu, theo yêu cầu người dùng. Native và JavaScript không đọc metadata build để cho phép gửi. Request, socket đang đăng nhập, cooldown và OCR xác nhận HUD giữ nguyên. Xem [cơ chế](docs/area-without-build-gate.md); kết quả bản trước ở [verification-1.11.3.md](docs/verification-1.11.3.md).

## Build và kiểm tra cục bộ

- Build C++20 x64 `/O2 /MT /W4` thành công: MSVC 19.44.35228.0, Windows SDK 10.0.26100.0, WebView2 SDK 1.0.4370.26.
- ManagerTests 10/10; AreaTests đạt; UpdaterTests 33/33.
- JavaScript 46/46, không lỗi. Kiểm tra tích hợp cho phép build chưa có trong danh sách và thiếu hoàn toàn parser/metadata build, vẫn gửi đúng frame, vẫn chặn cooldown. Sai origin/path, chưa vào world, trang ẩn, canvas thiếu/lệch, socket đóng và nhiều socket vẫn không gửi.
- Không chạy lại các bộ integration/restart updater vì không đổi updater. Kết quả lịch sử ở tài liệu 1.11.2.

Lệnh đã chạy từ project:

```powershell
.\build.ps1 -WebView2Sdk (Resolve-Path ..\manager-deps\webview2).Path -BuildDirectory ..\manager-build-1.11.4 -TestWorkspace ..\manager-tests-1.11.4 -RunTests
```

JavaScript được kiểm tra bằng `npm test` trong bản sao source/tests có dependencies đã pin tại workspace kiểm tra; có thể tái lập bằng `npm ci; npm test` ở project.

## Kiểm thử trên game thật

Không mở/điều khiển giao diện game cho bản này. Chưa kiểm chứng đổi khu/OCR thực tế trên server ở game build mới. Bỏ khóa hash cho phép tiếp tục dùng request hiện có; không chứng minh trước rằng protocol/HUD của mọi build tương lai không thay đổi. Trạng thái đã gửi nhưng chưa xác nhận vẫn được báo riêng.

Preset theo ảnh đang làm riêng, vẫn được lưu trong stash và không đóng gói. Danh sách tương thích đồ họa/eco/render không đổi.

## Gói phát hành

Chữ ký RSA3072 và hash payload được UpdaterTests xác minh. ZIP có đúng 9 tệp được phép, CRC đạt và payload/manifest/chữ ký trùng gói đã kiểm tra. SHA256 ZIP: `C35A420BA151AECE2473E6B4EBB23A13D544CFF9259C9429779A4C345E7A6042`.

Sau phát hành: tải lại ZIP công khai qua HTTPS và đối chiếu SHA256 trùng gói đã kiểm tra; nguồn `releases/latest/download/release.manifest` trỏ đúng 1.11.4. Không khởi chạy updater hay game trên máy người dùng để kiểm tra lần này.
