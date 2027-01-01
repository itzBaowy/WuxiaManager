# Kiểm chứng Bát Hoang Manager 1.11.23

Bản Windows x64 chỉ quản lý client trên máy. Gói phát hành không chứa Worker Linux.

## Tương thích client

- Kiểm tra trên hai bộ WebAssembly và metadata v39 khớp phiên bản của game, `0e6e8458077b` và `8175dfd27d20`. Cả hai đều tìm được bảng khu, lệnh truyền tống, danh mục bản đồ, túi chính và thiết lập nhân vật. Bản thử cũ có tên hàm WebAssembly đầy đủ cũng đạt.
- Trên `8175dfd27d20`, vị trí trường State của GameSession là 40 byte và Rows của ShardView là 60 byte tính từ đầu đối tượng. Manager tra theo tên trong từng client. Khi thiếu bảng đăng ký, bộ đọc đối chiếu toàn bộ danh sách kiểu với bảng con trỏ trường và từ chối nếu có nhiều kết quả.
- Đã mở màn hình đăng nhập của game trong Chrome với hồ sơ trống. Trên `8175dfd27d20`, tìm thấy một EmberfallApp, tra được Vọng Nguyệt Trúc Hồ (39) và Khai Linh Thạch (6910). Chưa đăng nhập nhân vật để kiểm tra chuyển khu, trả phí truyền tống hoặc đối chiếu số lượng trong túi thật.
- Kiểm tra ngoại tuyến bằng `node tools/check-area-binding.mjs Web.wasm global-metadata.dat` với hai tệp lấy từ cùng bản game. SHA-256 của Web.wasm bản `8175dfd27d20` là `E4B5E4FD78C05D3E43659A396C14165E2A711AC831BB450C58C71E457B871684`. SHA-256 của global-metadata.dat là `F18765585DC4C33518F8506E7924B9D79A04147CE6968758563F87BE2A42F675`.

## Kiểm tra cục bộ

- `npm ci` và `npm test` đạt 82/82. Kiểm tra truyền tống bao gồm quy đổi chỉ số khu, tên map sai và trường hợp game từ chối.
- `.\build.ps1 -RunTests` với WebView2 SDK 1.0.4370.26 đạt 11/11 bài native, bộ kiểm tra khu và 33 kiểm tra trình cập nhật.
- Chạy riêng `--area-smoke` và `--inventory-smoke` với `--data-dir` trống. Hai cửa sổ thử cùng chọn khu 22. Thử túi xác nhận phân biệt vật phẩm khóa, cập nhật số lượng, ghim theo tên và kết nối lại.
- `tests/updater_integration.py` đạt 34/34. `tests/restart_smoke.ps1` xác nhận cả cập nhật và phục hồi bản cũ với hai phiên thử.
