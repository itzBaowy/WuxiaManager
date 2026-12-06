# Đổi khu không khóa mã build — 1.11.4

Theo yêu cầu người dùng ngày 2026-12-06, đổi khu không còn phụ thuộc danh sách hash game đã biết. Request sáu byte giữ nguyên; không tự dò protocol hay cập nhật danh sách build khi khởi động.

`bhlAreaView()` không nhận/đọc build. Native gọi readiness và transport mà không dùng `BhlBuilds.documentBuild`. Trang game có hash mới, không có biến `build`, hoặc đổi cú pháp khai báo đều không bị chặn chỉ vì metadata. Danh sách `BhlBuilds.verified.area` được giữ làm dữ liệu lịch sử, không tham gia cho phép gửi request. Các danh sách đồ họa/eco/render không thay đổi.

Trước khi gửi vẫn cần:

- Đúng origin `https://bathoangluc.online`, đúng đường dẫn `/play/`.
- Có mốc nhân vật đã vào thế giới `ef:world`, canvas hiển thị đúng vị trí và trang không bị ẩn.
- Đích là số nguyên 1..50; có đúng một socket đang mở đến `wss://bathoangluc.online/ws`.
- Đọc HUD trước khi gửi; nếu đã ở khu đích thì không gửi. Tôn trọng cooldown 60 giây.

Sau khi gửi, bộ xác nhận HUD vẫn cần các lần đọc khu đích ổn định. Không xác nhận được thì trả trạng thái chưa xác nhận/lỗi; không dùng `SENT` làm bằng chứng thành công. Combat, khu đầy, cooldown và điều kiện server vẫn có hiệu lực.

Kiểm thử cục bộ bao phủ hash chưa có trong danh sách, thiếu hoàn toàn metadata/parser, world chưa vào, sai origin/path, trang ẩn, canvas thiếu/lệch, socket đóng/nhiều socket và cooldown. Không điều khiển giao diện hoặc chạy game để kiểm thử bản này. Khả năng tương thích protocol/HUD của các build tương lai chưa thể xác nhận trước.
