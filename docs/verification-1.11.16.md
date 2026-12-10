# Kiểm chứng 1.11.16

## Dấu boss trên bảng khu

Trên build game `483416f3863d`, `KhuPicker.Refresh` dùng trường Boolean `ShardRow.Boss` để vẽ dấu boss và đọc riêng `ShardRow.Event` để vẽ dấu sự kiện. Trên WebAssembly hiện tại, hai trường nằm ở byte 26 và 27 tính từ đầu đối tượng. Manager tra vị trí trường bằng tên khi chạy. Khi đủ điều kiện, Manager gọi `GameSession.MoveToShard` sau khi kiểm tra `ShardRowRoom` và `ShardRowBlocker`. Đây là thao tác di chuyển của client mà nút chọn khu sử dụng.

Ngày 10/12/2026, tại Ngọc Liên Trạch (map 9), bảng khu của một nhân vật đang chơi có 40 khu. Lần đọc lúc 13:16:00,841 UTC+7 thấy dấu boss ở khu 1. Lần đọc lúc 13:16:01,864 thấy dấu ở 1, 4, 16, 18 và 20, trong khi dấu sự kiện chỉ ở khu 1. Ảnh người chơi cung cấp xác nhận đúng năm khu có đầu lâu. Đây là thời điểm thay đổi quan sát được ở client. Người chơi tự chuyển sang khu 4. Phép đo thực tế chỉ đọc dữ liệu.

## Hai boss ở Liệt Dương Sa Mạc

Tra `Bosses.All` và so khớp nguyên tên trong `BossDef.Name` để phân biệt bản gốc với biến thể Kim Đan. Với hai bản gốc, đối chiếu `BossDef.Spots[].MapId` với `Maps.Name` và lấy `Bosses.HoursOf(def.Kind)` trên client đang chạy.

| Boss | ID loại | Map trong các điểm xuất hiện cấu hình sẵn | Khung giờ của nhóm boss |
| --- | --- | --- | --- |
| Sơn Tiêu Vương | 950 | Liệt Dương Sa Mạc (2), 1 điểm | 01, 03, 07, 09, 11, 13, 15, 17, 19, 23 |
| Kim Hoàn Xà Vương | 952 | Liệt Dương Sa Mạc (2), 3 điểm | 00, 02, 04, 08, 10, 12, 14, 16, 18, 20, 22 |

Các mốc là lịch của nhóm boss trong client. Danh tính hoặc giờ xuất hiện thực tế của từng con cần bằng chứng trên phiên chơi. Manager dùng dấu đầu lâu mới của từng map để điều khiển.

## Kiểm tra Manager

Bài thử hai WebView cục bộ bật **Tự vào khu boss** qua nút của Manager, nhận dấu ở khu 4, gửi thao tác trên cả hai card, nhận lại trạng thái đã ở khu 4 rồi tắt nút. Nhật ký có một dòng phát hiện cho mỗi card. Bộ JavaScript đạt 61/61, bộ Manager đạt 10/10, bộ khu và 33 bài updater đều đạt.
