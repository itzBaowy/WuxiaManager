# Kiểm chứng 1.11.20

## Danh mục theo map

Đối chiếu ngày 10/12/2026 với client WebAssembly `483416f3863d`. Danh mục gồm 165 cặp map–ID boss trên 40 map, tương ứng 91 ID và 60 tên. Hộ Dược Yêu Vương dùng chung tên cho nhiều ID theo map. Danh sách thả xuống dùng ID để lưu lựa chọn và gửi yêu cầu.

- Lấy tên boss, điểm xuất hiện, điểm xuất hiện thứ hai, lịch và biến thể từ bảng dữ liệu mà Bách khoa dùng để vẽ trang Boss. Đối chiếu tên và ID với `Bosses.All` của client. [Bách khoa boss](https://bathoangluc.online/wiki/boss.html) · [Dữ liệu bản đồ và boss](https://bathoangluc.online/wiki/data/world.json)
- Đối chiếu `Shards.HasShards(mapId)`, `Bosses.KingOf(mapId)`, `Herbs.HasGuardBoss(mapId)` và `Herbs.GuardBossType(mapId)` trên client công khai. Chỉ giữ ID Hộ Dược khớp định nghĩa boss. Đọc bộ Tứ Quý từ `SeasonBosses.Of` và dùng bảng hoạt động cho giờ, bản đồ Hồn Thú Loạn Thành. [Bách khoa hoạt động](https://bathoangluc.online/wiki/hoat-dong.html) · [Dữ liệu hoạt động](https://bathoangluc.online/wiki/data/events.json)
- Lấy các map của Khích Nhãn Yêu từ bảng bậc và sinh lực theo map trong bài về Uyên. Boss trong phòng riêng và map mà client báo không chia khu nằm ngoài danh mục đổi khu. [Bách khoa Uyên](https://bathoangluc.online/wiki/uyen.html)

## Điều phối và kiểm thử

Windows x64, 71/71 bài JavaScript, 11/11 kiểm tra native, bộ kiểm tra khu và 33 kiểm tra updater đạt. Kiểm tra native duyệt toàn bộ cặp map–ID, bao gồm điểm xuất hiện thứ hai của Kim Hoàn Xà Vương ở Vân Tiêu Phế Tông và bản Kim Đan ở Ngọc Liên Trạch.

Chạy Manager với `--data-dir <thư-mục-thử> --area-smoke <kết-quả.json>`. Sáu WebView thử trên Liệt Dương Sa Mạc nhận đích 41, bỏ qua khu 31 và 40. Sau đó chuyển danh sách theo dõi sang Thạch Xà Lĩnh, chọn Thạch Giáp Thú Vương bằng giao diện. Cả sáu card báo đã gửi yêu cầu theo tên. Kiểm tra dùng mô hình game cục bộ. Chưa thử chuyển khu thật đến từng boss trong danh mục.
