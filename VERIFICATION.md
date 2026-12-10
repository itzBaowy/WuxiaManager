# Kiểm chứng 1.11.17

Trên Windows x64, chạy Manager với `--data-dir <thư-mục-thử-riêng> --area-smoke <kết-quả.json>`. Mỗi lần thử mở sáu WebView cục bộ. Chỉ card đầu tiên báo khu 4 có đầu lâu trên Liệt Dương Sa Mạc (map 2). Năm card còn lại chỉ bắt đầu báo bảng khu sau khi đã nhận lệnh di chuyển. Cả sáu đều gọi thao tác cho khu 4, báo đã ở đó, rồi dừng theo dõi khi tắt nút.

| Lần thử | Card phản hồi | Từ lúc Manager nhận bảng mới đến khi nhận phản hồi gửi lệnh của card cuối |
| --- | --- | --- |
| 1 | 6/6 | 4,51 ms |
| 2 | 6/6 | 4,81 ms |
| 3 | 6/6 | 5,09 ms |

Đo bằng `QueryPerformanceCounter`. Đây là phần điều phối trong Manager và các WebView thử nghiệm trên máy phát triển. Thời gian game phát bản cập nhật, độ trễ mạng và thời gian máy chủ xác nhận nhân vật đến khu cần đo riêng trên phiên chơi thật.

Trong lần kiểm tra giao diện với thư mục dữ liệu mới, ô theo dõi boss và ô truyền tống cùng hiện Liệt Dương Sa Mạc. Chọn Thanh Khê Thôn (ID 0), bật theo dõi, đóng rồi mở lại Manager. Cả hai ô khôi phục đúng map và tùy chọn vẫn bật.

Bộ JavaScript đạt 65/65 bài, bộ Manager đạt 10/10, bộ khu và 33 bài updater đều đạt. Bài thử JavaScript xác nhận card có thể gọi thao tác dù chưa có bảng khu của chính nó, card khác map không chuyển, game có thể từ chối và đợt mới có thể chọn lại cùng khu. Lần đo này dùng card thử, không di chuyển nhân vật thật.
