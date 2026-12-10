# Bát Hoang Manager

Ứng dụng Windows x64 quản lý các phiên game độc lập trong cùng cửa sổ. Bản 1.11 thêm launcher tự cập nhật qua GitHub Releases.

Góc trên bên phải hiển thị **Phiên bản** đang chạy và nút **Kiểm tra cập nhật**. Từ 1.11.2, nếu có bản mới, nút tự tải, xác minh chữ ký/hash rồi cập nhật và khởi động lại Manager. Không cần đóng app hay mở launcher bằng tay. Khi đã mới nhất hoặc lỗi kết nối, app hiện thông báo và tiếp tục chạy.

Các card đang chạy được mở lại sau khi khởi động lại; giữ thư mục dữ liệu, chế độ tiết kiệm, tùy chọn software rendering và các đường dẫn báo cáo đã chọn. Phiên game ngắt rồi kết nối lại, không giữ nguyên tiến trình/kết nối server. Không truyền mật khẩu qua dòng lệnh. Tải/xác minh lỗi thì giữ Manager và các game hiện tại; chỉ bắt đầu đóng khi tiến trình cập nhật đã xác nhận sẵn sàng. Tiến trình cập nhật chờ Manager và các game cũ thoát, mở bản mới rồi xác nhận cửa sổ chính. Nếu bản mới thoát trước khi xác nhận khởi động, mở lại binary cũ với cùng card/tùy chọn và cách ly phiên bản lỗi.

## Truyền tống nhanh

Trong **Màn hình game**, chọn một mục ở **Map đã lưu** hoặc nhập tên đầy đủ của bản đồ, chọn **Khu** rồi bấm **Truyền tống tất cả**. Mỗi client tra ID theo danh mục của game. Game xử lý phí, điều kiện di chuyển và khu còn chỗ. Trạng thái “đã gửi” đếm số client chấp nhận yêu cầu.

- **Dò và thêm** tra tên vừa nhập trong một card đã tải game rồi lưu tên chính thức và ID. Có thể nhập không dấu, chẳng hạn `vong nguyet truc ho`. Nếu tên không dấu khớp nhiều nơi, hãy nhập lại có dấu.
- Để thay một mục, chọn nó ở **Map đã lưu**, nhập tên địa điểm mới rồi bấm **Sửa theo tên đã nhập**. Manager kiểm tra ID trước khi lưu và báo nếu địa điểm đã có trong danh sách.
- **Xóa bản đồ** xóa mục đang chọn. Bạn có thể xóa cả bốn mục mặc định. Các thao tác quản lý danh sách không di chuyển nhân vật.

Manager lưu danh sách trên máy trong tệp `travel-maps.dat` ở thư mục dữ liệu của ứng dụng.

## Tự vào khu boss

Manager bỏ qua khu VIP **31–40** khi dò boss trên mọi map. Nếu chỉ các khu này có đầu lâu, Manager tiếp tục chờ.

Trong **Màn hình game**, chọn map cạnh **Tự vào khu boss**, chọn boss ở danh sách bên dưới rồi bật theo dõi. Đưa các card đến map đã chọn bằng **Truyền tống tất cả**. Manager lưu map và lựa chọn boss cho lần mở sau.

Danh sách theo dõi có 40 map đã đối chiếu với build game. Chọn map để hiện các boss có thể gặp ở đó. Ví dụ, **Liệt Dương Sa Mạc** có Sơn Tiêu Vương, Kim Hoàn Xà Vương, Liệt Dương Hạt Vương, Thanh Tiêu Tinh Long, Hộ Dược Yêu Vương và Khích Nhãn Yêu. Các bản tái hiện Kim Đan có lựa chọn riêng ở map xuất hiện. Kim Hoàn Xà Vương bản gốc cũng có mặt ở Vân Tiêu Phế Tông theo vị trí xuất hiện thứ hai.

Với boss theo giờ, Manager so sánh bảng khu trước và trong khung xuất hiện theo giờ Việt Nam. Hãy bật theo dõi trước giờ boss ra. Với boss lang thang có lượt ngẫu nhiên hoặc boss tái hiện, Manager theo dõi đầu lâu mới. Với Yêu Vương Tuần Sơn và các boss gắn với sự kiện bản đồ, Manager theo dõi khu có cả dấu boss lẫn dấu sự kiện. Một card nhận tín hiệu là đủ để Manager gửi ID map và ID boss đã chọn cho các card trên map. Bảng khu chỉ báo có boss. Trạng thái **đã gửi yêu cầu tìm** xác nhận thao tác ở client. Máy chủ quyết định đích đến. Xem [Bách khoa boss](https://bathoangluc.online/wiki/boss.html).

**Mọi boss** dùng được trên tất cả map. Khi card đầu tiên nhận dấu qua WebSocket, Manager phát lệnh chọn khu ngay cho nhóm. Nếu nhiều khu mới cùng có dấu trong một bản tin, Manager chọn khu có số nhỏ nhất. Không cần mở bảng khu. Combat, khu đầy và thời gian chờ do game xử lý.

Bật thêm **Chạy tới boss** để mỗi card dùng bộ tìm đường của game khi nhận được tọa độ mới của một boss còn sống trong đúng map và khu hiện tại. Chọn tên boss để Manager chỉ tìm đường tới ID đã chọn. Với **Mọi boss**, Manager chờ nếu chưa phân biệt được một đích duy nhất. Trạng thái **Đã tới ô boss** xuất hiện sau khi đọc lại vị trí nhân vật. Tắt ô này để ngừng tìm đường tự động. Tính năng hiện hỗ trợ client `483416f3863d`.

## Dùng trên máy/VPS

1. Tải ZIP `BatHoangManager-Setup-<version>.zip` trong [Releases](https://github.com/itzBaowy/WuxiaManager/releases/latest).
2. Giải nén vào một thư mục cố định. Giữ cả thư mục, gồm `BatHoangLauncher.exe`, `updater.ini` và `bundled/`.
3. Chạy `BatHoangLauncher.exe` hoặc tạo shortcut đến file này. VPS không GPU: chạy `VPS-Chay-khong-GPU.cmd` (`--vps` chọn software rendering và VPS Max).

Mỗi lần mở, launcher hiện bảng kiểm tra cập nhật, tải bản mới nếu có, xác minh chữ ký RSA3072/SHA256 và mở Manager. Không cần tải lại ZIP cho các bản cập nhật Manager tiếp theo. Kiểm tra chỉ diễn ra khi mở launcher; không có dịch vụ nền. Khi Manager đang chạy, launcher đưa cửa sổ đang mở lên và để việc cập nhật đến lần mở sau, giữ nguyên các phiên game.

Mất mạng, lỗi tải hoặc chữ ký/tệp sai: mở bản đã xác minh ở máy. Bản cập nhật thoát trước khi tạo xong cửa sổ chính: khôi phục bản trước, không thử lại phiên bản lỗi đó. Nếu bản mới treo khi khởi động, launcher báo lỗi và yêu cầu đóng cửa sổ đó; không mở chồng bản khác. Kiểm tra khởi động xác nhận cửa sổ Manager, không xác nhận đăng nhập/game/server.

Windows x64 + Microsoft Edge WebView2 Runtime vẫn là yêu cầu. Không kèm WebView2 Runtime. Nếu sao chép sang Windows user/máy khác, mật khẩu DPAPI từ máy cũ không giải mã được; thêm lại tài khoản trên máy mới.

## Dữ liệu

- Tài khoản/mật khẩu mã hóa, profile game và thiết lập: `%LOCALAPPDATA%\BatHoangManager` (giữ vị trí cũ).
- Các phiên bản và nhật ký cập nhật: `%LOCALAPPDATA%\BatHoangManagerUpdates`.
- Khóa ký phát hành: chỉ trên máy phát triển, mặc định `%LOCALAPPDATA%\BatHoangManagerPublisher\release-key.xml`. Sao lưu riêng tệp này. Không đưa lên GitHub/VPS hoặc gửi trong chat.

Launcher không sửa/xóa kho tài khoản. Phiên bản cũ được giữ trong `versions/`; chỉ xóa thủ công khi toàn bộ Manager/game đã đóng, và giữ phiên bản `current.txt` đang chỉ tới. Mỗi Windows user có cache riêng. Luôn mở cùng shortcut/thư mục launcher thay vì chạy EXE trong cache.

## Build và phát hành lần tiếp theo

Máy phát triển: Visual Studio 2022 Build Tools, C++ desktop x64, Windows SDK; PowerShell 7; Git for Windows + Git Credential Manager đã đăng nhập tài khoản có quyền ghi repo. Runtime VC++ liên kết tĩnh `/MT`, C++20. WebView2 SDK được pin `1.0.4370.26` và kiểm tra SHA256 trong `build.ps1`. Node 24.19.0 và jsdom 26.1.0 dùng cho kiểm thử JS.

```powershell
# Trong thư mục project đã sửa mã nguồn, dùng phiên bản mới chưa từng phát hành:
.\tools\Publish-Release.ps1 -Version 1.11.13
```

Lệnh đổi version, build, chạy kiểm tra native, ký bản cập nhật, tạo ZIP và tải lên một draft Release; chỉ công bố sau khi đủ bốn asset. Cần giữ nguyên khóa ký đã dùng cho launcher đầu tiên. Không tạo khóa mới mỗi lần build. Mã nguồn được commit/push riêng bằng Git; lệnh phát hành chỉ tải binary/assets, không tự commit các sửa đổi của bạn.

```powershell
# Build/test thủ công, không công bố:
.\build.ps1 -RunTests
npm ci
npm test

# Kiểm thử updater bằng chương trình giả; dùng thư mục test mới ngoài repo:
python .\tests\updater_integration.py --workspace C:\Temp\bhl-updater-check-1

# Kiểm tra tải/giao nhận/khởi động lại và rollback bằng hai WebView giả lập:
# Cần khóa ký phát hành trên máy phát triển, không gọi game thật.
.\tests\restart_smoke.ps1 -Workspace C:\Temp\bhl-restart-check-1
```

Nguồn cập nhật: `https://github.com/itzBaowy/WuxiaManager/releases/latest/download`. Mỗi release gồm `release.manifest`, `release.sig`, `BatHoangManager.exe`, ZIP cài lần đầu. Manifest chỉ chứa version, URL payload cố định theo tag, kích thước, SHA256, phiên bản giao thức launcher và kênh stable. Không chứa tài khoản/token.

Khóa công khai được nhúng trong launcher (`src/launcher-public-key.blob`). HTTPS giữ xác minh chứng chỉ mặc định; không gửi cookie hay thông tin đăng nhập Windows. Chỉ test harness riêng cho phép HTTP tại `127.0.0.1`. Lưu phiên bản mới trong thư mục riêng, chuyển `current.txt` bằng thao tác đổi tên nguyên tử; không ghi đè EXE đang chạy. Không tự thay thế launcher: nếu sau này đổi giao thức/khóa tin cậy, cần phát hành bộ launcher mới một lần.

## Check mảnh và Hành trang

Trong **Màn hình game**, bấm **Check mảnh** trên một card để xem các vật phẩm đang ghim của nhân vật đó. Manager gộp những vật phẩm trùng tên, hiển thị tổng số lượng và phần khóa/tự do. Số trong ngoặc là chênh lệch so với lần đầu đọc đủ hành trang của card từ khi mở Manager. Đóng rồi mở lại card trong cùng buổi vẫn giữ mốc này.

Mở **Hành trang** để so sánh các card, ghim hoặc bỏ ghim vật phẩm theo tên, lọc theo tài khoản và xem từng ID. **Đọc từ game** làm mới số liệu mà phiên client đã đồng bộ. Dữ liệu lưu của card đang chờ hoặc đã đóng được tách khỏi tổng đang chơi. Phạm vi là túi chính của nhân vật.

## Cài đặt khi vào nhân vật

Từ **1.11.12**, Manager lưu các cài đặt Hiển thị, Đồ họa và Tự động vào profile của từng card trước khi tải game. Khi vào nhân vật, Manager tìm các hàm cài đặt theo tên trong client đang chạy, đối chiếu tài khoản rồi áp dụng và đọc lại giá trị. Thay đổi mã build không chặn hai bước này. Nếu client đổi định dạng hoặc thiếu hàm cài đặt, Manager báo lỗi ở bước tương ứng. Bạn có thể chỉnh trong phiên hiện tại. Preset được áp dụng lại ở lần vào sau.

- **Hiển thị** ẩn người chơi khác, tên trên đầu, số sát thương, chữ chạy hội thoại, tab Dị tượng Trúc Cơ, hiệu ứng, pháp bảo, động phủ người khác và con trỏ kiếm. Tắt thu phóng, rung màn hình và camera đột phá.
- **Đồ họa** bật đồ họa nhẹ, tắt thời tiết, giảm chớp sáng. Tắt ngày đêm, đêm sáng hơn, chuyển động cây nước và chỉ số FPS trong game.
- **Tự động** tắt tự đánh, bật tự tụ lực chiêu, chọn Liên tục và Đuổi theo. Tắt tránh boss và tinh anh. Bật hồi sinh lực ở 50%, hồi linh lực ở 20%, ưu tiên đan Tự động cho cả hai. Bật hồi sinh sau 5 giây và tự bế quan khi thoát. Game yêu cầu có động phủ để bế quan. Tắt tự tìm đường.

Nút **Bật** trong mục Tiết kiệm pin của ảnh là thao tác mở chế độ treo của game. Preset giữ nút ở trạng thái đó. Bấm **Esc** để xem ba trang cài đặt.

## Chế độ treo

Chọn chế độ ở thanh công cụ. Manager áp dụng cho các phiên đang mở và các card mở sau đó. Bên cạnh tên card, FPS là số khung Unity được phép vẽ mỗi giây trong khoảng đo ít nhất hai giây. Card hiện “chờ FPS” cho tới khi đo được nhịp. Từ **1.11.11**, tất cả chế độ FPS và VPS dùng vòng lặp Unity và ngữ cảnh WebGL của phiên đang mở, kể cả sau khi game đổi mã build.

- **Treo ≤10 FPS / ≤15 FPS** giới hạn cả cập nhật và hình ảnh, kể cả khi thao tác.
- **VPS · Hình 1 FPS** vẽ khoảng một lần mỗi giây khi treo và giữ nhịp xử lý game. **VPS · Ẩn hình khi treo** vẽ khi có thao tác.
- **VPS Max** giới hạn cập nhật ở 30 nhịp/giây và dừng vẽ khi treo. Trong các chế độ VPS, thao tác trên game mở lại hình trong năm giây.

## Phạm vi game

Từ **1.11.9**, mỗi lần bấm **Đổi khu tất cả**, Manager chuyển số khu đến hàm chọn khu của game trên từng card. Các lượt bấm liên tiếp được xử lý theo thứ tự. Manager tra số khu trong danh sách của chính game và gọi cùng hàm mà biểu tượng khu trên HUD sử dụng. Game xử lý thời gian hồi, giao chiến và các điều kiện khác. **Đã chuyển lựa chọn cho game** xác nhận lời gọi đã hoàn tất. Chức năng này không dùng OCR hay bộ đếm hồi riêng.

Từ **1.11.10**, chức năng đổi khu tự tra hàm và trường dữ liệu trong client đang chạy. Khi game cập nhật nhưng giữ giao diện chọn khu tương thích, nút tiếp tục hoạt động dù mã build và vị trí hàm thay đổi. Manager tra một lần cho mỗi phiên và dùng lại kết quả. Nếu game thay cấu trúc khiến Manager không nhận diện được hàm, card sẽ báo lý do. Xem [kết quả kiểm thử](VERIFICATION.md).

Tài liệu API được dùng: [WinHTTP redirect/TLS options](https://learn.microsoft.com/en-us/windows/win32/winhttp/option-flags), [BCryptVerifySignature](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptverifysignature), [GitHub Releases API](https://docs.github.com/en/rest/releases/releases).
