# Kiểm chứng 1.11.19

Manager loại các bit 30–39 của bảng khu trước khi so sánh các đợt boss và chọn khu cho nhóm. Chúng tương ứng với khu 31–40 trên giao diện.

- Kiểm tra từng khu từ 1 đến 50 xác nhận chính xác cả hai biên của dải VIP.
- Với hai dấu ở khu 31 và 40, bộ dò cục bộ trả về danh sách trống. Khi dấu ở khu 40 chuyển sang khu 41, bộ dò chọn 41. Lệnh tự động trỏ đến 31 hoặc 40 bị bỏ qua ở cả bốn chế độ chọn boss.
- Chạy bản Windows x64 với `--data-dir <thư-mục-thử> --area-smoke <kết-quả.json>`. Một WebView nhận bản tin gộp có dấu ở khu 31, 40 và 41. Cả sáu WebView nhận đích 41. Phép kiểm tra chọn boss theo tên trong cùng mô hình cũng đạt.
- Đạt 70/70 bài JavaScript, 11/11 kiểm tra native, bộ kiểm tra khu và 33 kiểm tra updater. Phiên bản này được thử bằng dữ liệu cục bộ.

[Kết quả đối chiếu bảng khu trên phiên thật ở bản 1.11.18](docs/verification-1.11.18.md)
