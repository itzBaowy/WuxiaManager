# Kiểm chứng 1.11.1 — 2026-12-05

Thay đổi: hiển thị phiên bản đang chạy và nút kiểm tra cập nhật trong Manager. Không thay đổi logic/game protocol. Kết quả 1.11.0 được giữ tại `docs/verification-1.11.0.md`.

- Build C++20 x64 `/O2 /MT /W4`, MSVC 19.44.35228.0, Windows SDK 10.0.26100.0: thành công, lượt cuối không cảnh báo.
- Native: ManagerTests 10/10, AreaTests đạt bộ kiểm tra cục bộ hiện có, UpdaterTests 33/33.
- JavaScript: 45/45, Node 24.19.0, jsdom 26.1.0.
- Updater integration: 26/26. Tám kiểm tra mới bao phủ bản mới/đã mới nhất/bản phát triển mới hơn, kiểm tra lại, hủy, chữ ký sai, manifest bị sửa và mất mạng. Các kiểm tra xác nhận không tải EXE, không khởi chạy Manager và không ghi cache/dữ liệu khi chỉ kiểm tra phiên bản. 18 kiểm tra cập nhật/rollback trước đó vẫn đạt.
- UI smoke với dữ liệu mới tách riêng, gọi nút thật qua WM_COMMAND và nguồn HTTPS GitHub thực tế: `passed=true`, version hiển thị, nút bị khóa trong khi kiểm tra và bật lại sau đó, bố cục vừa cửa sổ. Trước phát hành, app 1.11.1 so với GitHub 1.11.0 trả `ahead`.
- Kiểm tra trực quan bằng computer-use: dòng `Phiên bản 1.11.1` và nút hiển thị đúng ở góc trên bên phải; bấm nút xuất hiện thông báo đang dùng 1.11.1 mới hơn bản phát hành 1.11.0. Đóng thông báo và đóng cửa sổ dữ liệu thử bình thường.
- Sau phát hành: chạy nguyên launcher 1.11.0 từ gói cũ với dữ liệu thử mới. Cache ban đầu 1.11.0; launcher tải/kiểm chữ ký/khởi chạy 1.11.1 qua GitHub HTTPS thật, nhật ký `outcome=updated`, không warning. UI smoke của binary vừa tải trả `passed=true`, `latestVersion=1.11.1`, `outcome=up-to-date`; version và trạng thái nút đều đúng.
- ZIP công khai tải lại từ GitHub trùng gói local đã kiểm tra, SHA256 `B88D13CD274F925BBCE37506CF0D58A64B1ED41FBECA48D9886C8BAA8AC56A05`; 9 tệp được cho phép, CRC và chữ ký/hash payload đạt.
- Tất cả kiểm tra dùng dữ liệu riêng hoặc chương trình giả. Không đọc vault thật, không đăng nhập hay thao tác tài khoản game. Chưa thử trên VPS.

Lệnh tái lập trong thư mục project:

```powershell
.\build.ps1 -RunTests
npm ci
npm test
python .\tests\updater_integration.py --workspace C:\Temp\bhl-updater-1.11.1-check
.\bin\BatHoangManager.exe --data-dir C:\Temp\bhl-update-ui-new-data --update-smoke C:\Temp\bhl-update-ui-result.json
```

`--update-smoke` bắt buộc dùng thư mục dữ liệu chưa tồn tại, không khởi tạo WebView/game, tự kiểm tra nguồn GitHub và ghi JSON rồi đóng cửa sổ. Kết quả `ahead`, `up-to-date` hoặc `available` phụ thuộc release mới nhất tại thời điểm chạy. Lỗi mạng/chữ ký là lỗi kiểm tra, không được hiển thị thành “đã mới nhất”.
