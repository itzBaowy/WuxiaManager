# Kiểm chứng 1.11.2 — 2026-12-05

Thay đổi: nút kiểm tra cập nhật tự tải bản mới, xác minh, đóng app/game cũ rồi khởi động lại, mở lại các card và giữ tùy chọn VPS. Không thay đổi protocol hoặc logic game. Kết quả cũ ở `docs/verification-1.11.1.md`.

- Build C++20 x64 `/O2 /MT /W4`, MSVC 19.44.35228.0, Windows SDK 10.0.26100.0: thành công, không cảnh báo ở lượt cuối.
- ManagerTests 10/10; AreaTests đạt bộ kiểm tra cục bộ; UpdaterTests 33/33; JavaScript 45/45 (Node 24.19.0, jsdom 26.1.0).
- Updater integration 34/34: tám kiểm tra mới bao phủ tải/stage bản mới, cùng version/bản phát triển mới hơn, không tải lại payload đã xác minh, hủy, chữ ký sai, payload thiếu và phiên bản đã bị cách ly. `current.txt` giữ nguyên trong giai đoạn tải/stage; chưa khởi chạy binary hay chạm dữ liệu tài khoản.
- Restart smoke thành công bằng hai WebView giả lập: gọi nút trong Manager, stage gói cục bộ đã ký, giao nhận với helper, chờ Manager và hai tiến trình game cũ thoát, mở Manager/tiến trình mới, đọc lại vault thử và mở lại hai card. Giữ `ecoMode=3`, software rendering và mute; `settingsPreserved=true`, `newProcesses=true`, `restoredCards=2`.
- Restart smoke rollback: payload EXE giả lập bản 1.11.3 được ký hợp lệ nhưng cố ý thoát trước tín hiệu khởi động. Helper tự chạy lại binary Manager 1.11.2 ban đầu, mở lại hai card/cùng tùy chọn, ghi `outcome=rollback`, cách ly `1.11.3`. Không đổi con trỏ hiện hành sang phiên bản lỗi.
- Lượt thành công dùng chính binary 1.11.2 làm gói self-restart cục bộ; lượt rollback dùng EXE stub. Đây là kiểm thử cơ chế cập nhật/khởi động lại, không phải đã phát hành hoặc thử game build 1.11.3.
- Sau phát hành: tải/stage EXE 1.11.2 từ GitHub HTTPS thật bằng `Stage` với currentVersion giả lập 1.11.1; trả `outcome=staged`. Sau đó dùng chính gói đã tải để chạy giao nhận/khởi động lại thật với hai WebView thử. Binary tải từ GitHub báo `passed=true`, mở lại 2 card, giữ mode3/software rendering/mute; helper báo `outcome=updated`, đã chờ hai tiến trình game cũ. Đây vẫn là dữ liệu thử, không phải kiểm chứng game thật.
- ZIP tải lại công khai trùng gói đã kiểm tra; SHA256 `5E027313930E0BDCFF2CE114597814CFE0849D341DD7F4414CAA02E4882004CD`. Gói gồm 9 tệp được cho phép, CRC và signature/hash payload đạt.
- Không sử dụng/đọc vault thật, không đăng nhập hay điều khiển tài khoản game thật. Chưa kiểm thử trên VPS hay xác nhận tự vào lại nhân vật với build game mới.

Lệnh tái lập từ thư mục project:

```powershell
.\build.ps1 -RunTests
npm ci
npm test
python .\tests\updater_integration.py --workspace C:\Temp\bhl-updater-1.11.2
.\tests\restart_smoke.ps1 -Workspace C:\Temp\bhl-restart-1.11.2
```

`restart_smoke.ps1` yêu cầu khóa ký cục bộ trên máy phát triển; dùng thư mục dữ liệu/cache mới và hai card `fixture_one`/`fixture_two`, không gọi website game. Tất cả mật khẩu thử ở vault DPAPI thử; không truyền mật khẩu qua dòng lệnh hoặc đưa vault/key vào gói phát hành.

Tải/xác minh/giao nhận helper lỗi trước khi đóng thì giữ app đang chạy. Helper không force-kill tiến trình. Nếu tiến trình cũ không thoát trong 30 giây hoặc bản mới không xác nhận startup, helper báo lỗi; không mở chồng phiên khác. Tín hiệu startup xác nhận cửa sổ Manager, không xác nhận kết nối server/đăng nhập game.
