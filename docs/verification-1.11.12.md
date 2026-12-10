# Kiểm chứng 1.11.12

## Lưu profile và đọc lại bằng game

Ngày 07/12/2026, trang /play/ phục vụ build f9f41f6c515c. Trên profile Chrome thử mới, Manager ghi 36 khóa PlayerPrefs cho tài khoản thử trước khi tải game. Mở client thật bằng chính profile đó, đọc 19 tùy chọn hiển thị và đồ họa qua hàm của game ở màn hình đăng nhập. Cả 19 khớp với preset. Nhánh cài đặt nhân vật trả về trạng thái chờ ở màn hình đăng nhập.

## Đối chiếu cài đặt nhân vật

Bộ tra tìm được 79 phương thức, gồm cả các hàm tìm đối tượng ứng dụng, trên từng cặp Web.wasm và global-metadata.dat của build 93e26b68c056 và f9f41f6c515c. Có thể tái lập bằng lệnh sau:

~~~powershell
node tools/check-area-binding.mjs Web.wasm global-metadata.dat
~~~

Phép thử trên client thật xác minh được lớp Emberfall.State.GameSession trên build mới. Bài thử mô phỏng kiểm tra đúng tài khoản, các mức hồi phục, lựa chọn đan, áp dụng lại khi quay về màn chọn nhân vật và xử lý dữ liệu không tương thích. Chưa dùng nhân vật thật để kiểm tra lại trang Tự động trong đợt này.

## Build và kiểm thử Manager

Build MSVC x64 thành công. ManagerTests đạt 10/10, AreaTests đạt, UpdaterTests đạt 33/33. Bài --graphics-smoke chạy hai lần trên cùng profile WebView2 riêng, cả hai lần đều xác nhận đã ghi và đọc lại cài đặt. Bộ JavaScript kiểm tra thêm cách ly tùy chọn giữa các tài khoản, định dạng PlayerPrefs, tương thích đổi khu và tối ưu FPS. Xem [kiểm chứng 1.11.11](docs/verification-1.11.11.md).
