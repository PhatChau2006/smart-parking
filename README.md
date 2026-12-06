# Smart Parking V2

ESP32 điều khiển cảm biến và thanh chắn. Node-RED xử lý MQTT, Dashboard, Supabase, Gemini và Gmail SMTP.

- `IoT.ino` là firmware ESP32. Điền cấu hình Wi-Fi và broker trước khi nạp.
- `flows.json` là flow Smart Parking V2.
- `settings.js` cấu hình Node-RED.
- `schema.sql` khởi tạo bảng lịch sử trên Supabase.

Chạy `npm ci` rồi `npm start`. Mở http://127.0.0.1:1887/editor/. Broker mặc định là HiveMQ local trên cổng 1883. Điền các biến Supabase, Gemini và SMTP trong Environment Variables của tab rồi Deploy. Giữ các giá trị đó riêng khi xuất hoặc commit flow.
