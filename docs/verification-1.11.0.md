# Kiểm chứng 1.11.0 — 2026-12-05

- MSVC x64 19.44.35228.0, Windows SDK 10.0.26100.0, C++20 `/O2 /MT /W4`: build thành công, lượt cuối không có cảnh báo.
- ManagerTests: 10/10; AreaTests: đạt các kiểm tra input/HUD/OCR/readback cục bộ hiện có.
- JavaScript: 45/45 với Node 24.19.0, jsdom 26.1.0.
- Updater unit: 33/33 (manifest/version/path, HTTPS, SHA256, quoting, chữ ký sai).
- Updater integration: 18/18, dùng EXE giả và HTTP 127.0.0.1 trong test harness riêng. Gồm cập nhật đầu tiên, không tải lại cùng version, chống downgrade, khôi phục sau crash, cách ly version lỗi, chữ ký/manifest/payload hỏng, tải thiếu, timeout khởi động, thử lại, giữ Manager đang chạy, PE sai, HTTP404, offline cache, offline cài đầu, lỗi khi không có bản dùng được và phục hồi cache hỏng từ bundle đã ký.
- Gói ZIP: 9 tệp được cho phép, kiểm tra CRC đạt; binary trong bundle trùng binary đã ký; `UpdaterTests verify` xác nhận RSA/SHA256/size.
- GitHub production: đã phát hành `v1.11.0` tại `itzBaowy/WuxiaManager`; test harness với cache trống/không bundle đã tải qua HTTPS thực tế, xác minh chữ ký/hash, chạy Manager 1.11.0 và nhận tín hiệu khởi động (`outcome=updated`, không warning).
- EXE launcher trong gói portable đã chạy luồng kiểm tra feed GitHub thật, mở Manager bằng `--vps` với thư mục dữ liệu thử riêng rồi thoát bình thường. Nhật ký: `outcome=current`, `version=1.11.0`, warning trống. Launcher được chạy ẩn cho smoke này; không coi đó là kiểm chứng trực quan bố cục cửa sổ cập nhật.
- Cả hai lượt HTTPS thật đều dùng `--host-smoke` cục bộ: hai WebView độc lập, mute, bố cục/focus và đóng một phiên giữ phiên còn lại đều đạt. Không gọi trang đăng nhập/game; không đọc vault thật.
- Không kiểm thử đăng nhập hay thao tác bất kỳ tài khoản game nào trong đợt này. Chưa kiểm chứng trên VPS.

Lệnh tái lập:

```powershell
.\build.ps1 -RunTests
npm ci
npm test
python .\tests\updater_integration.py --workspace C:\Temp\bhl-updater-check-1
.\bin\UpdaterTests.exe verify .\dist\1.11.0 .\src\launcher-public-key.blob
```

Các kết quả về tương thích, tải boss và bộ nhớ/CPU game từ bản cũ không được coi là kiểm chứng mới của 1.11.0.
