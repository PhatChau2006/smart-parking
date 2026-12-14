# Smart Parking

## Chạy trên Windows

Mở PowerShell tại thư mục dự án. Cài Node.js LTS trước khi chạy.

```powershell
npm.cmd install
Copy-Item .env.example .env
npm.cmd start
```

Điền cấu hình trong `.env` trước khi chạy. Khi sửa `.env`, khởi động lại Node-RED. Mở [Editor](http://127.0.0.1:1888/editor/) hoặc [Dashboard](http://127.0.0.1:1888/dashboard). Nếu cổng đang bận, sửa `SMART_PARKING_PORT` và mở URL theo cổng mới.

## Cấu hình dịch vụ

- **MQTT** — Khởi động broker trước. Nếu broker chạy cùng máy với Node-RED, dùng `MQTT_HOST=127.0.0.1` và `MQTT_PORT=1883`. Nếu broker yêu cầu tài khoản, điền thêm `MQTT_USERNAME` và `MQTT_PASSWORD`. ESP32 dùng IP mạng nội bộ của máy chạy broker và cùng cổng MQTT. Chỉ chạy một flow xử lý thật cho cùng bãi đỗ để tránh ghi dữ liệu hoặc gửi email trùng.
- **Supabase** — Điền Project URL, publishable key và secret key của project nhóm. Với project mới, chạy `schema.sql` trong SQL Editor để tạo bảng lịch sử. Với project nhóm đã có bảng, dùng cấu hình hiện có. Nếu Confirm email đang bật, tài khoản mới cần xác nhận email.
- **Gemini** — Điền `GEMINI_API_KEY` và tên model mà khóa của nhóm có quyền dùng trong `GEMINI_MODEL`. Luồng đăng nhập dùng Supabase Auth và có thể cấu hình riêng với Gemini.
- **Gmail SMTP** — Điền Gmail gửi ở `SMTP_USER`, mật khẩu ứng dụng ở `SMTP_PASS` và địa chỉ nhận ở `ALERT_TO`. Gói dùng `smtp.gmail.com` cổng 465. Mở node Gmail trong Editor để cấu hình tài khoản gửi.
- **ESP32** — Mở `SmartParking.ino`, điền Wi-Fi, host MQTT và thông tin broker của máy chạy thật trước khi upload.

## Tìm code khi vấn đáp

| Chức năng | Điểm cần chỉ trong Editor hoặc mã nguồn |
|---|---|
| Điều khiển thanh chắn | Nút Mở/Đóng → Function kiểm tra và xử lý lệnh → MQTT Out → `callback()` trong firmware |
| Giám sát chỗ đỗ | MQTT In nhận ba ô → kiểm tra và tổng hợp → Dashboard A1–A3 |
| Ghi và đọc Supabase | Node HTTP Request POST ghi lịch sử và GET đọc lịch sử |
| Đăng ký, đăng nhập | HTTP In → kiểm tra tài khoản → HTTP Request Supabase Auth → tạo cookie → HTTP Response |
| Phiên Dashboard | `setting.js` giữ phiên trong RAM, kiểm tra Dashboard và làm mới token khi cần |
| Cảnh báo email | MQTT nhiệt độ → soạn email và chống gửi trùng → node e-mail và nhánh Catch khi gửi lỗi |
| Chatbot | HTTP In → truy vấn lịch sử → HTTP Request Gemini → HTTP Response |

Chia sẻ mã nguồn và `.env.example`. Mỗi thành viên cấu hình `.env` trên máy của mình.
