# Kiểm chứng 1.11.10

## Tương thích đổi khu qua hai build

Ngày 07/12/2026, trang game phục vụ build f9f41f6c515c. Manager tra mục nhập phương thức theo assembly, lớp, tên và tham số trong metadata IL2CPP v39, đối chiếu số tham số của hàm trong bảng WebAssembly và lấy vị trí các trường từ dữ liệu đăng ký kiểu. Phép tra không dùng mã build. Nút vẫn đi qua hàm KhuPicker.Clicked của game.

| Build | SHA-256 của Web.wasm | Vị trí ToggleKhuPicker | Vị trí Clicked |
| --- | --- | ---: | ---: |
| 93e26b68c056 | D7766636E5CD87B5581088B1212A668587E98C09ED3A93E49FD4F86D1DCD3183 | 49805 | 50617 |
| f9f41f6c515c | 702F21809008F7552E8A0EECBB46EB491D989D41DE015B80E705A5AD04941D93 | 50011 | 50823 |

Tái lập ngoại tuyến bằng lệnh dưới với hai tệp thuộc cùng một build. Bài kiểm tra nạp WASM gốc, đặt bản metadata của game vào bộ nhớ, tra bảng hàm, xác nhận kết quả được lưu theo phiên và xác nhận lỗi khi thiếu metadata.

~~~powershell
node tools/check-area-binding.mjs Web.wasm global-metadata.dat
~~~

## Kiểm tra trên trang game

Trong Chrome với profile mới, mở /play/ của game và đợi Unity khởi tạo. Trên chính bộ nhớ của phiên này, Manager tìm được Clicked ở vị trí 50823 và tìm được đối tượng EmberfallApp bằng các hàm vừa tra. Lượt kiểm tra thực hiện trước khi đăng nhập. Chưa kiểm thử chuyển khu của nhân vật thật trên máy chủ ở bản phát hành này.

## Kiểm tra Manager

Build MSVC x64 thành công. ManagerTests đạt 10/10, AreaTests đạt, UpdaterTests đạt 33/33 và JavaScript đạt 50/50. Hai WebView2 mô phỏng trong bài --area-smoke đều nhận hai lượt chọn theo thứ tự. Các bài JS kiểm tra mã build lạ, thiếu bộ đọc mã build, cấu trúc không tương thích và việc game từ chối yêu cầu. Xem [kiểm chứng 1.11.9](docs/verification-1.11.9.md).
