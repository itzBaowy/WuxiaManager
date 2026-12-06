# Kiểm chứng 1.11.8

## Đổi khu tất cả

Chạy bản x64 bằng `BatHoangManager.exe --data-dir <thư-mục-riêng> --area-smoke <tệp-kết-quả.json>`. Hai phiên WebView2 mô phỏng có nút mở bảng và 50 nút khu. Bài thử phóng to card đầu tiên, giữ card thứ hai ở nền, rồi chọn khu 22 và 23 liên tiếp trước khi lượt đầu hoàn tất.

Cả ba lần chạy đều đạt. Trong mỗi lần, cả hai trang nhận đủ hai thao tác theo đúng thứ tự. Trang mô phỏng nhận lần bấm thứ hai nhưng giữ nhân vật ở khu 22 để kiểm tra trường hợp game từ chối. Manager ghi nhận thao tác chọn và không chờ xác nhận khu đến. Chưa thử đổi khu trên máy chủ thật trong lần phát hành này.

## Build và kiểm thử

MSVC x64 build thành công. ManagerTests đạt 10/10, AreaTests đạt, UpdaterTests đạt 33/33, JavaScript đạt 45/45. Đã chạy riêng bộ đọc HUD trên ảnh game đã lưu của khu 50. Xem [kết quả bản 1.11.7](docs/verification-1.11.7.md).
