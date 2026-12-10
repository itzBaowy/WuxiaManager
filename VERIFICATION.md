# Kiểm chứng 1.11.13

## Truyền tống bản đồ và khu

Ngày 10/12/2026, dùng WebView2 của Manager và một tài khoản đã vào nhân vật để đối chiếu trên client `483416f3863d`. Tra tên bản đồ từ danh mục của client. Quan sát yêu cầu WebSocket sau khi chọn đích và nhận lại bản đồ, khu từ bản tin vào bản đồ của máy chủ.

| Đích | Khu trong game | Yêu cầu quan sát được (hex) | Bản đồ và chỉ số khu máy chủ trả về |
|---|---:|---|---|
| Vong Hồn Cổ Thành | 2 | 11 1C 02 02 | 14, 1 |
| Liệt Dương Sa Mạc | 3 | 11 04 04 02 | 2, 2 |
| Thanh Khê Thôn | 1 | 11 00 00 02 | 0, 0 |

Thử lại ba đích theo đúng thứ tự trên bằng hàm truyền tống của client mà nút mới gọi. Cả ba lượt có cùng yêu cầu và đích đến như luồng chọn trên bản đồ. Manager dùng kết quả trả về của client cho dòng trạng thái sau mỗi lần bấm. Game quản lý phí và điều kiện truyền tống.

## Kiểm tra nhiều card

Bài thử `--area-smoke` chạy hai tiến trình WebView cục bộ, giữ một card ở nền. Bấm hai lệnh truyền tống liên tiếp với bản đồ và số khu khác nhau, xác nhận cả hai card xử lý đúng thứ tự và đúng đích. Chạy thực tế trên máy chủ game dùng một tài khoản. 53 bài kiểm tra JavaScript, 10 bài kiểm tra Manager, bộ kiểm tra khu và 33 bài kiểm tra updater đều đạt.
