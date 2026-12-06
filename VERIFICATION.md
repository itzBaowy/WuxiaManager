# Kiểm chứng 1.11.5

**Sửa giới hạn FPS trên game build 93e26b68c056.** Đường chạy Unity trong Web.framework.js dùng kết quả false của preMainLoop để bỏ cập nhật. Module.ctx và GLctx cùng trỏ tới context WebGL hiện tại. Hash SHA256 framework công khai lấy ngày 2026-12-06 là 689fadee2d0ba6bceae74f364bc477b6480b494c85b25d8d232503f87830c2d7.

Manager áp dụng lại chế độ được chọn khi WebView chuyển trang và khi phiên con kết nối với cửa sổ chính. Sự kiện chuột/phím giữ giới hạn ở chế độ 10/15. Nhãn trên card đo số khung được phép vẽ theo thời gian thực. Khi thao tác ở chế độ VPS, Manager cho vẽ hình trong năm giây.

Bộ kiểm tra JS đạt 47/47, native đạt 10/10, AreaTests đạt và updater đạt 33/33. MSVC đã build cả Manager và launcher Windows x64.

## Đo vòng lặp và WebGL

Dùng Edge headless, context WebGL2 với SwiftShader, đồng hồ thực, requestAnimationFrame và nguyên thân hàm runIter trích từ framework trên. Trang kiểm thử cục bộ mô phỏng mốc vào thế giới và đưa một lệnh clear vào mỗi cập nhật. Bộ đếm độc lập đếm lệnh tới context bên dưới bộ giới hạn. Mỗi chế độ chạy 2,4 giây.

| Chế độ | Cập nhật/giây | Lệnh clear chuyển tới WebGL |
| --- | ---: | ---: |
| Bình thường | 299,6 | 720 |
| 15 FPS | 14,6 | 35 |
| 10 FPS | 10,0 | 24 |
| VPS hình 1 FPS | 299,7 | 3 |
| VPS ẩn hình | 299,7 | 1 |
| VPS Max | 28,7 | 1 |
| Trở về bình thường | 299,6 | 720 |

Các số này đo cảnh WebGL kiểm thử, chưa đo nhân vật đang chiến đấu, sáu tài khoản hoặc CPU/RAM trên VPS. Lịch sử bản trước ở [verification-1.11.4.md](docs/verification-1.11.4.md).
