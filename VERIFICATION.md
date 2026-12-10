# Kiểm chứng 1.11.18

## Bảng khu trên phiên chơi thật

Ngày 10/12/2026 lúc 13:47:31 UTC+7, nhân vật thử đang ở khu 1, Liệt Dương Sa Mạc. Bộ giải mã của Manager đọc được dấu boss tại khu **2 và 26** từ WebSocket. Dữ liệu mà bảng khu của game dùng để hiển thị có 40 hàng, cũng đánh dấu boss ở khu **2 và 26**. Một lần đối chiếu trước đó cho thấy cả hai danh sách đều trống. Phép đo trên phiên thật chỉ đọc và yêu cầu làm mới bảng khu.

Trên client `483416f3863d`, bản tin bảng khu có mã 170. Khung 222 có thể chứa nhiều bản tin con với độ dài riêng. Mỗi hàng khu có cờ boss và cờ sự kiện riêng. Để lặp lại phép đo, giải mã một bản tin bảng khu trên kết nối của nhân vật, so sánh map, khu hiện tại và các khu có cờ boss với `ShardView.Rows` trên cùng phiên. Số khu hiển thị bắt đầu từ 1.

## Chọn boss theo map

Trên cùng client, `BossDef.Name` xác nhận Sơn Tiêu Vương (950), Kim Hoàn Xà Vương (952) và Liệt Dương Hạt Vương (963). Hai boss đầu có điểm xuất hiện cấu hình trên map 2. `Bosses.KingOf(2)` trả 963. Lịch `Bosses.HoursOf` của hai boss đầu được ghi ở [kết quả kiểm chứng trước](docs/verification-1.11.16.md). Hai nhóm của Kim Hoàn Xà Vương và Liệt Dương Hạt Vương có chung các mốc giờ trong danh mục.

Manager dùng cờ trên bảng khu và lịch để phát hiện thời điểm gửi. Khi người chơi đã chọn tên, card gọi `GameSession.GoBossKhu(mapId, bossType)`. Đã xác minh chữ ký phương thức trên build này. Phép thử phiên thật chưa xác nhận máy chủ đã đưa một nhân vật tới từng boss.

## Kiểm thử bản phát hành

- 69 bài JavaScript đạt, gồm khung gộp trên WebSocket cục bộ, bản tin lỗi, phiên kết nối thay đổi, chọn đúng ID cho cả ba boss và chống gửi lặp trong cùng đợt.
- Build Windows x64 đạt 11/11 kiểm tra native, kiểm tra chọn khu và 33 kiểm tra updater. Kiểm tra theo lịch tái hiện dấu khu có sẵn trước 14 giờ và dấu mới sau 14 giờ.
- Chạy Manager với `--data-dir <thư-mục-thử> --area-smoke <tệp-kết-quả.json>`. Trong mô hình sáu WebView, một card báo dấu đã đủ để điều phối cả sáu. Bài thử chuyển sang Liệt Dương Hạt Vương bằng danh sách của Manager và xác nhận cả sáu card nhận yêu cầu theo tên.
