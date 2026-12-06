# Kiểm chứng 1.11.3 — 2026-12-06

Thay đổi: bật đổi khu cho game build `93e26b68c056` sau khi đối chiếu đường gọi WebAssembly, thêm chẩn đoán frame đổi khu UI. Không thay bộ mã hóa hoặc thuật toán OCR. Preset cài đặt đang dở được lưu riêng, không đóng gói. Kết quả updater của bản trước ở [verification-1.11.2.md](docs/verification-1.11.2.md).

## Build và kiểm tra cục bộ

- C++20 x64 `/O2 /MT /W4`, MSVC 19.44.35228.0, Windows SDK 10.0.26100.0; WebView2 SDK 1.0.4370.26: build thành công.
- ManagerTests: 10/10.
- AreaTests: đạt kiểm tra đầu vào, HUD, grid, blocker, đồng thuận crop và trạng thái xác nhận khu.
- UpdaterTests: 33/33.
- JavaScript: 46/46, không lỗi; Node 24.19.0, jsdom 26.1.0. Bao phủ readiness build mới, danh sách tương thích riêng theo tính năng và phân biệt frame UI với frame gửi trực tiếp.

Lệnh build đã chạy từ project với SDK và thư mục test ngoài repo:

```powershell
.\build.ps1 -WebView2Sdk (Resolve-Path ..\manager-deps\webview2).Path -BuildDirectory ..\manager-build-1.11.3 -TestWorkspace ..\manager-tests-1.11.3 -RunTests
```

JS được chạy bằng `npm test` trong bản sao `src/` và `tests/` tại workspace kiểm tra có dependencies đã pin. Có thể tái lập bằng `npm ci; npm test` tại project.

## Đối chiếu build game

Quan sát opcode `320` cùng hai đối số trong mã WASM; xem [chi tiết và hash asset](docs/area-93e26b68c056.md). Đây là bằng chứng tĩnh. Frame UI sáu byte và chuyển khu trên server của build mới **chưa được kiểm chứng lại**.

## Kiểm thử trên game thật

Đã mở Manager 1.11.3 với đúng hai card được phép 001/002. Chưa hoàn tất đổi khu UI, đổi khu tất cả hoặc OCR xác nhận khu đích. Dừng điều khiển giao diện theo yêu cầu người dùng. Không chạy thêm tài khoản, không đo VPS, không khẳng định giảm CPU/RAM trên build mới.

## Gói phát hành

Đã ký bằng khóa RSA3072 hiện có, `UpdaterTests verify` xác minh chữ ký và payload 1.11.3 thành công. ZIP có đúng 9 tệp được phép, CRC đạt, EXE/manifest/chữ ký trong ZIP trùng gói đã kiểm tra. SHA256 ZIP: `E47C065EB0977C983236CE37C1C89381002C32F68D4FFB6CB07BB43B13E11DFE`.
