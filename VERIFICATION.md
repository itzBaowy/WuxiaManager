# Kiểm chứng 1.11.9

## Đường gọi đổi khu

Trang /play/ khai báo build 93e26b68c056. SHA-256 của Web.wasm dùng để đối chiếu là D7766636E5CD87B5581088B1212A668587E98C09ED3A93E49FD4F86D1DCD3183. Dùng bảng phần tử WebAssembly và thuộc tính phương thức trong DLL do Cpp2IL trích xuất để đối chiếu các slot. Trên HUD, ToggleKhuPicker (slot 49805) mở KhuPicker. Clicked của KhuPicker là slot 50617, chỉ số hàm WebAssembly 71358. KhuWindow là một lớp khác. Manager lấy đúng chỉ số hàng từ danh sách mà KhuPicker dùng và gọi Clicked một lần cho mỗi lượt chọn được trình chọn tiếp nhận.

## Kiểm thử hàm của game

Đã chạy ngoại tuyến thân hàm WebAssembly 71358 của build trên, với bộ nhớ phiên và các hàm phụ thuộc mô phỏng. Bridge chọn đúng hàng khu 4 trong danh sách đảo thứ tự. Hai lượt bấm đi vào hàm gốc. Lượt được phép đi đến bước gửi mô phỏng. Khi hàm kiểm tra của game trả lý do chặn, lượt thứ hai đi đến thông báo và dừng trước bước gửi. Không có kết nối đến máy chủ game trong phép thử này.

## Build và kiểm thử Manager

Build MSVC x64 thành công. ManagerTests đạt 10/10, AreaTests đạt, UpdaterTests đạt 33/33 và JavaScript đạt 48/48. Bài thử tích hợp dùng tùy chọn --area-smoke cùng --data-dir riêng. Hai WebView2, gồm một card nền, chạy mã chọn khu của Manager với mô hình client cục bộ. Mỗi card nhận đủ hai lượt bấm (khu 22 rồi khu 23). Chưa thử đổi khu trên nhân vật thật ở bản phát hành này. Xem [kiểm chứng 1.11.8](docs/verification-1.11.8.md).
