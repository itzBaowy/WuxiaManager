# Kiểm chứng 1.11.11

## Giới hạn FPS và giảm vẽ

Manager bật chế độ đã chọn sau khi có dấu hiệu vào thế giới của game. Các chế độ FPS và VPS dùng vòng lặp của Unity. Chế độ giảm vẽ gắn vào các hàm vẽ có sẵn khi Unity tạo ngữ cảnh WebGL. Đã thử mã build lạ, thiếu khai báo build, ngữ cảnh WebGL xuất hiện muộn và khôi phục hàm ban đầu khi tắt tối ưu.

## Phép đo trên client game

Ngày 07/12/2026, client công khai phục vụ build f9f41f6c515c. Dùng cửa sổ Chrome headless với profile mới và SwiftShader. Tại màn hình đăng nhập, gọi bộ điều khiển FPS của Manager với điều kiện sẵn sàng được bật riêng cho phép đo. Mỗi chế độ ổn định 1,5 giây trước khi lấy mẫu khoảng 4,8 giây. Số liệu dưới đây là số khung Unity được phép vẽ và số lượt vòng lặp thực thi trên giây. Chưa đo trong trận hoặc trên sáu tài khoản.

| Chế độ | Nhịp cập nhật/giây | Khung được phép vẽ/giây |
| --- | ---: | ---: |
| Treo ≤10 FPS | 9,35 | 9,35 |
| Treo ≤15 FPS | 14,13 | 14,13 |
| VPS · Hình 1 FPS | 58,71 | 1,04 |
| VPS · Ẩn hình khi treo | 57,89 | 0 |
| VPS Max | 29,15 | 0 |

Sau phép đo, hai hàm vòng lặp được phục hồi về đúng tham chiếu ban đầu.

## Build và kiểm thử

Build MSVC x64 thành công. JavaScript đạt 51/51, ManagerTests đạt 10/10, AreaTests đạt, UpdaterTests đạt 33/33. Xem [kiểm chứng 1.11.10](docs/verification-1.11.10.md).
