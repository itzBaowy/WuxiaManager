# Kiểm chứng 1.11.7

## Đổi khu tất cả

Chạy Manager với `--data-dir` trỏ tới thư mục riêng và `--area-smoke` trỏ tới tệp kết quả. Hai phiên WebView2 dùng socket mô phỏng, cùng ở khu 15. Khi yêu cầu khu 15, mỗi phiên ghi nhận đúng một lần gửi và trả về “Đã gửi yêu cầu”. Lần bấm tiếp theo chọn khu 23, cả hai phiên báo đang trong thời gian chờ. Số lần gửi vẫn là [1, 1]. Trang mô phỏng không cung cấp ảnh khu hoặc sự kiện đến khu. Lượt kiểm tra này chạy hoàn toàn cục bộ.

## Build và kiểm thử

MSVC x64 build thành công. ManagerTests đạt 10/10, AreaTests đạt, UpdaterTests đạt 33/33 và bộ JavaScript đạt 49/49. Kết quả cho bản trước nằm trong [kiểm chứng 1.11.6](docs/verification-1.11.6.md).
