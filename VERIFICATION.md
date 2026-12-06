# Kiểm chứng 1.11.6

**Build game** `93e26b68c056`. Trước khi mở game, Manager cập nhật PlayerPrefs trong cùng giao dịch IndexedDB với bản sao dự phòng rồi đọc lại các giá trị có kiểu số và chuỗi. Trong game, bộ áp dụng nhận diện tài khoản, kiểm tra nhân vật đã vào thế giới, đối chiếu giá trị qua các hàm cài đặt của client và chỉ thay mục đang lệch. Ưu tiên đan HP/MP dùng lựa chọn Tự động của nhân vật. Phục hồi sau 5 giây được áp dụng kể cả khi profile mới chưa có ID nhân vật.

## Kiểm tra trên game

Mở đồng thời hai card thử được chỉ định, vào nhân vật, đóng Manager, mở lại và vào lại cả hai. Trên binary cuối, cả hai cửa sổ con đều hiện “Đã áp dụng cài đặt cho nhân vật.” sau khi game đọc lại thiết lập. Đã kiểm tra ở trạng thái nhân vật đang chơi. Lượt này không so ảnh từng pixel của ba trang và không đo hiệu năng VPS.

## Kiểm tra cục bộ

MSVC C++20 x64 build thành công. ManagerTests đạt 10/10, AreaTests đạt, UpdaterTests đạt 33/33, JavaScript đạt 49/49. Hai bài kiểm tra mới bao phủ kiểu dữ liệu, cách ly giữa các tài khoản, giữ nguyên phím tắt đan, cài đặt theo ID nhân vật và việc áp dụng lại sau khi quay về màn chọn nhân vật.

Các slot phương thức và trường dữ liệu ở `src/character_preset.js` được đối chiếu với bảng phần tử WebAssembly bằng WABT 1.0.42 và metadata IL2CPP của đúng build. Phần này chỉ bật cho build đã đo. Kết quả kiểm tra FPS bản trước ở [verification-1.11.5.md](docs/verification-1.11.5.md).
