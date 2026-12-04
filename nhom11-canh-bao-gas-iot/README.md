# Hệ thống IoT cảnh báo rò rỉ khí gas và giám sát chất lượng không khí

Đồ án môn **Internet of Things**, Nhóm 11, Trường Đại học Công Thương TP. Hồ Chí Minh. Nhóm mô phỏng một khu bếp trên Wokwi để theo dõi tín hiệu gas, nhiệt độ, độ ẩm và lửa. ESP32 xử lý cảnh báo tại chỗ. Người dùng có thể xem trạng thái van gas, nguồn điện, còi và quạt trên dashboard.

![Dashboard trong kịch bản gas vượt ngưỡng, trích Hình 3.3 của báo cáo](images/dashboard.jpg)

[Tải báo cáo Word](docs/Nhom11_Canh_bao_Gas_IoT.docx) · [Tải slide thuyết trình](docs/Nhom_11.pptx)

## Mô hình hoạt động như thế nào?

MQ-2 cung cấp tín hiệu gas qua đầu vào analog. DHT22 đo nhiệt độ và độ ẩm, còn công tắc trong mô phỏng đóng vai trò cảm biến lửa. Khi phát hiện nguy hiểm, ESP32 điều khiển các đầu ra mô phỏng việc đóng van gas, ngắt điện và phát còi. LED riêng thể hiện trạng thái quạt. ESP32 cũng phục vụ giao diện web, hỗ trợ đồng bộ Firebase Realtime Database và gửi thông báo Telegram khi đã cấu hình dịch vụ.

![Mạch ESP32 và các thiết bị trong Wokwi, trích Hình 3.2 của báo cáo](images/mach-wokwi.png)

## Ngưỡng trong mã nguồn

| Chế độ | Điều kiện trong mô phỏng |
| --- | --- |
| Hoạt động (active) | Cảnh báo từ 1.000 ADC hoặc 60 °C. Mức nguy hiểm từ 2.000 ADC hoặc 67 °C. |
| Nghỉ (idle) | Từ 1.000 ADC hoặc 60 °C, chương trình xử lý theo mức nguy hiểm. |
| Cả hai chế độ | Tín hiệu lửa được ưu tiên xử lý khẩn cấp. |

Trong phiên bản này, hàm `adcToPPM()` trả lại giá trị ADC đầu vào. Nhãn ppm trên giao diện vì vậy chỉ mang tính minh họa. Báo cáo có ảnh cho tình huống gas vượt ngưỡng. Nhóm chưa kiểm thử trên phần cứng thật.

## Chạy mô phỏng trong Visual Studio Code

1. Cài tiện ích **PlatformIO IDE** và **Wokwi for VS Code**, rồi mở thư mục chứa `platformio.ini`.
2. Sao chép `include/credentials.example.h` thành `include/credentials.h`. Mẫu dùng Wi-Fi mô phỏng Wokwi-GUEST. Để thử Telegram hoặc Firebase, điền thông tin dịch vụ của bạn vào bản sao này.
3. Trong PlatformIO, chọn **Build** cho môi trường `az-delivery-devkit-v4`. Bước này tạo firmware theo đường dẫn trong `wokwi.toml`.
4. Mở bảng lệnh bằng **Ctrl + Shift + P**, chọn **Wokwi: Start Simulator**. Khi web server đã khởi động và cổng chuyển tiếp hoạt động, mở [dashboard cục bộ](http://localhost:8180).
5. Chọn chế độ hoạt động, tăng tín hiệu MQ-2 trên mạch mô phỏng rồi quan sát thời điểm dashboard đổi mức cảnh báo. So sánh trạng thái van, nguồn và còi trước và sau khi tín hiệu đạt 2.000 ADC.

## Đọc mã nguồn

| Tệp | Nội dung |
| --- | --- |
| [src/main.cpp](src/main.cpp) | Khởi tạo thiết bị, kết nối mạng và chạy vòng lặp chính. |
| [include/config.h](include/config.h) | Chân GPIO, chu kỳ đọc và các ngưỡng dùng trong firmware. |
| [src/logic.cpp](src/logic.cpp) | Xét mức cảnh báo và điều khiển thiết bị theo chế độ. |
| [src/webserver](src/webserver) | Giao diện dashboard và API do ESP32 phục vụ. |
| [src/firebase](src/firebase) | Kết nối và đồng bộ dữ liệu với Firebase. |
| [diagram.json](diagram.json) | Linh kiện và dây nối trong Wokwi. |

**Nhóm thực hiện:** Vũ Nguyễn Minh Khôi, Huỳnh Thanh Tùng, Phạm Đoàn Gia Linh.  
**Giảng viên hướng dẫn:** Thầy Võ Hoàng Hải.
