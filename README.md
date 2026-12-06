# Smart Parking V2

ESP32 đọc cảm biến và điều khiển thanh chắn. HiveMQ chuyển bản tin MQTT giữa ESP32 và Node-RED. Node-RED phục vụ Dashboard và kết nối Supabase, Gemini, Gmail SMTP.

## 1. Cài HiveMQ Lab bằng Docker Desktop trên Windows

1. Cài và mở [Docker Desktop](https://docs.docker.com/desktop/setup/install/windows-install/). Chờ Docker Engine chạy, rồi mở PowerShell và chạy `docker version`. Kết quả cần có cả **Client** và **Server**.
2. Đăng nhập [HiveMQ Platform](https://app.hivemq.com/), chọn **Download HiveMQ Software → Lab Package → Docker**. Dùng khóa Lab do HiveMQ cấp cho tài khoản của bạn. [Hướng dẫn HiveMQ Lab](https://docs.hivemq.com/hivemq-platform/get-started-with-hivemq.html#run-hivemq-on-docker)
3. Chạy hai dòng sau trong PowerShell. Khi được hỏi, dán khóa Lab của bạn.

   ```powershell
   $env:HIVEMQ_LICENSE_KEY = Read-Host "Nhập khóa HiveMQ Lab"
   docker run -d --name hivemq -p 127.0.0.1:8080:8080 -p 127.0.0.1:1883:1883 --pull=always -e HIVEMQ_LICENSE_KEY -e HIVEMQ_LOG_BASED_CLUSTERING_ENABLED=true hivemq/hivemq4:latest
   ```

   Lần đầu Docker sẽ tải image. Hai cổng được mở cho chính laptop để thử local. Cổng `1883` dùng cho MQTT và `8080` dùng cho HiveMQ Control Center.

4. Kiểm tra container và broker.

   ```powershell
   docker ps --filter "name=hivemq"
   docker logs --tail 30 hivemq
   Test-NetConnection 127.0.0.1 -Port 1883
   ```

   Container cần hiện **Up**, log báo HiveMQ đã khởi động và PowerShell hiện `TcpTestSucceeded : True`.

### Những lần chạy sau

Mở Docker Desktop, rồi bấm **Start** ở dòng `hivemq` trong **Containers** hoặc chạy `docker start hivemq`. Lệnh `docker run` ở trên dùng cho lần tạo container.

### Nếu cổng 1883 đang bận

Nếu Mosquitto đang dùng cổng đó, có thể dừng Mosquitto trong **Windows Services**. Nếu muốn giữ Mosquitto chạy, dùng `-p 127.0.0.1:1884:1883` khi tạo container HiveMQ. Đổi **Port** trong Node-RED thành `1884` theo bước bên dưới. Nếu đã tạo container với ánh xạ cũ, dừng và đổi tên container cũ trước khi tạo container mới cùng tên `hivemq`.

## 2. Chạy Node-RED V2

Cài Node.js, rồi chạy trong thư mục đã clone:

```powershell
npm ci
npm start
```

`npm ci` cài thư viện lần đầu. Những lần sau chạy `npm start`. Mở [Node-RED Editor](http://127.0.0.1:1887/editor/). Node-RED tự nạp `flows.json`.

- **MQTT:** Flow đã cấu hình HiveMQ local tại `127.0.0.1:1883`. Nếu dùng cổng khác, mở **Nhận MQTT · ba ô đỗ → bút chì cạnh broker → Port**, rồi **Update → Done → Deploy**. Với listener local trong hướng dẫn này, giữ TLS tắt. Node MQTT hiện **connected** khi kết nối thành công.
- **Supabase, Gemini và SMTP:** Mở **Smart Parking · V2 → Environment Variables**, điền giá trị vào các dòng có sẵn, rồi **Done → Deploy**. Nếu tạo project Supabase mới, chạy [schema.sql](schema.sql) một lần trong SQL Editor để tạo bảng lịch sử. Giữ khóa dịch vụ riêng khi chia sẻ flow.
- **ESP32 thật:** Điền Wi-Fi và cấu hình broker trong [IoT.ino](IoT.ino) trước khi nạp. Để ESP32 kết nối, broker cần có listener truy cập được trên mạng nội bộ và firmware cần dùng IP nội bộ của laptop. Ánh xạ `127.0.0.1` trong hướng dẫn trên dùng cho lần thử ngay trên laptop.

## Tệp chính

- [IoT.ino](IoT.ino) chứa firmware ESP32.
- [flows.json](flows.json) chứa flow Node-RED V2.
- [settings.js](settings.js) cấu hình Node-RED.
- [schema.sql](schema.sql) khởi tạo bảng lịch sử trên Supabase.
