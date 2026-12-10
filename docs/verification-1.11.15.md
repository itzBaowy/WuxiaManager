# Kiểm chứng 1.11.15

Ngày 10/12/2026, tra tên trên client game đã tải ở trang chơi trả về Vọng Nguyệt Trúc Hồ (ID 39), Thạch Xà Lĩnh (15), Liệt Dương Sa Mạc (2) và Thanh Khê Thôn (0). Hàm tra chấp nhận tên không dấu và khoảng trắng thừa. Tên thử không có trong danh mục trả về `MAP_UNKNOWN`. Việc kiểm tra trên client thật chỉ đọc danh mục.

Bài thử hai WebView cục bộ gửi liên tiếp hai lựa chọn truyền tống, thêm Vọng Nguyệt Trúc Hồ từ tên không dấu, thử thêm trùng rồi thay mục đó bằng Kinh Cức Lâm. Bài thử đọc lại danh sách trên đĩa sau khi sửa và sau khi xóa hết. Trong lần kiểm tra khởi động lại riêng với thư mục dữ liệu mới, Manager hiện bốn mục mặc định. Sau khi xóa cả bốn bằng nút **Xóa bản đồ**, đóng và mở lại Manager, danh sách vẫn có 0 mục.

Bộ JavaScript đạt 56/56 bài, bộ Manager đạt 10/10, bộ khu và 33 bài updater đều đạt. Bài tra tên riêng xác nhận việc dò không gọi hàm truyền tống.
