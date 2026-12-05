# 🛡️ Hệ thống IoT cảnh báo rò rỉ khí gas và giám sát chất lượng không khí

**Nhóm 11 · Môn Internet of Things · Trường Đại học Công Thương TP.HCM**

[Báo cáo Word](nhom11-canh-bao-gas-iot/docs/Nhom11_Canh_bao_Gas_IoT.docx) · [Slide thuyết trình](nhom11-canh-bao-gas-iot/docs/Nhom_11.pptx) · [Mã nguồn ESP32](nhom11-canh-bao-gas-iot/src)

## 1. Tổng quan đề tài

Nhóm mô phỏng một khu bếp trên Wokwi. ESP32 đọc tín hiệu gas từ MQ-2, nhiệt độ và độ ẩm từ DHT22, cùng tín hiệu lửa từ công tắc giả lập. Khi phát hiện nguy hiểm, ESP32 điều khiển hai relay mô phỏng việc khóa van gas và ngắt nguồn điện. Người dùng theo dõi trạng thái thiết bị trên dashboard.

![Dashboard trong kịch bản gas vượt ngưỡng](nhom11-canh-bao-gas-iot/images/dashboard.jpg)

*Hình 1. Ảnh dashboard trong báo cáo khi chạy kịch bản TC2. Van và nguồn ở trạng thái ngắt, còi và quạt ở trạng thái bật.*

**Cùng một số đo, vì sao van có lúc mở, có lúc đóng?** Giả sử gas ở mức 1.500 ADC, nhiệt độ 30 °C, không có lửa và không có can thiệp thủ công:

| Chế độ | Cách ESP32 xét ngưỡng | Kết quả trong mô hình |
|---|---|---|
| Trong ca nấu | 1.500 đã đạt ngưỡng cảnh báo 1.000 và còn dưới ngưỡng nguy hiểm 2.000 | Bật quạt, giữ van mở và tiếp tục cấp điện |
| Ngoài ca nấu | 1.500 đã đạt ngưỡng khẩn cấp 1.000 | Đóng van, ngắt nguồn và bật quạt |

MQ-2 trong chương trình trả về số đọc ADC. Dashboard gốc dùng nhãn ppm, nhưng nhóm chưa hiệu chuẩn cảm biến để xác định nồng độ khí thực tế. Độ ẩm được dùng để theo dõi môi trường. Các đầu vào quyết định mức cảnh báo là gas, nhiệt độ và tín hiệu lửa.

## 2. Kiến trúc kết nối

| Lớp | Thành phần | Vai trò trong đồ án |
|---|---|---|
| Cảm nhận và chấp hành | MQ-2, DHT22, công tắc, ESP32, relay, còi, LED, LCD | Thu tín hiệu, xét ngưỡng theo ca và cập nhật thiết bị tại chỗ |
| Mạng | Wi-Fi, HTTP và HTTPS | Cho trình duyệt đọc dữ liệu ESP32 và kết nối thiết bị với các dịch vụ từ xa |
| Ứng dụng | Dashboard ESP32, Node-RED, Firebase, Telegram | Hiển thị dữ liệu, trình diễn kịch bản, đồng bộ số đo và gửi cảnh báo |

Dashboard gốc đọc dữ liệu trực tiếp từ API của ESP32 tại `/api/data`. Firebase lưu dữ liệu từ thiết bị. Telegram nhận thông báo khi bot đã được cấu hình. Node-RED cung cấp một giao diện riêng để trình diễn. Khi khởi động, firmware chờ kết nối Wi-Fi trước khi vào vòng lặp giám sát.

## 3. Cấu trúc dự án

| Tệp hoặc thư mục | Khi nào cần mở? |
|---|---|
| [src/main.cpp](nhom11-canh-bao-gas-iot/src/main.cpp) | Xem bước khởi động, dòng hiển thị “IoT Nhom 11” trên LCD và lệnh đọc MQ-2 |
| [include/config.h](nhom11-canh-bao-gas-iot/include/config.h) | Kiểm tra chân GPIO và ngưỡng gas, nhiệt độ |
| [src/logic.cpp](nhom11-canh-bao-gas-iot/src/logic.cpp) | Theo dõi điều kiện đổi mức cảnh báo và lệnh điều khiển relay |
| [src/webserver](nhom11-canh-bao-gas-iot/src/webserver) · [src/firebase](nhom11-canh-bao-gas-iot/src/firebase) | Xem giao diện web, API của ESP32 và phần đồng bộ Firebase |
| [diagram.json](nhom11-canh-bao-gas-iot/diagram.json) | Mở sơ đồ đấu nối trên Wokwi |
| [Flow Node-RED](nhom11-canh-bao-gas-iot/flows_backup_before_nhom11_v2.json) | Import các node và giao diện giám sát của nhóm vào Node-RED |

## 4. Sơ đồ mạch và chân ESP32

![Mạch Wokwi của Nhóm 11](nhom11-canh-bao-gas-iot/images/mach-wokwi.png)

*Hình 2. Hai relay đại diện cho van gas và nguồn điện. Một LED biểu thị trạng thái quạt.*

| Linh kiện | Chân ESP32 | Chức năng |
|---|---|---|
| MQ-2, chân AOUT | GPIO 34 | Đọc mức tín hiệu gas qua ADC |
| DHT22, chân DATA | GPIO 4 | Đọc nhiệt độ và độ ẩm |
| Công tắc giả lập lửa | GPIO 15 | Tạo tình huống phát hiện lửa |
| Relay van gas / relay nguồn | GPIO 25 / 26 | Mô phỏng đóng van và ngắt điện |
| Còi | GPIO 27 | Phát tín hiệu cảnh báo |
| LED trạng thái / LED quạt | GPIO 14 / 13 | Báo trạng thái hệ thống và hoạt động của quạt |
| LCD 16×2, giao tiếp I²C | SDA 21 / SCL 22 | Hiển thị tên nhóm lúc khởi động, sau đó hiển thị thông số và cảnh báo |

## 5. Chạy thử

### Chạy mạch ESP32 trên Wokwi

1. Tải dự án và mở thư mục chứa [platformio.ini](nhom11-canh-bao-gas-iot/platformio.ini) bằng VS Code có PlatformIO IDE và Wokwi.
2. Sao chép [credentials.example.h](nhom11-canh-bao-gas-iot/include/credentials.example.h) thành `include/credentials.h`. Điền thông tin dịch vụ riêng trên máy nếu cần thử Firebase hoặc Telegram.
3. Chọn **PlatformIO → Build**, sau đó mở bảng lệnh và chọn **Wokwi: Start Simulator**.
4. Khi ESP32 đã kết nối, mở [dashboard ESP32](http://localhost:8180) hoặc [dữ liệu JSON](http://localhost:8180/api/data) trên máy chạy mô phỏng. Cổng 8180 được khai báo trong [wokwi.toml](nhom11-canh-bao-gas-iot/wokwi.toml).

### Mở giao diện Node-RED

1. Tải tệp **Flow Node-RED** ở mục 3. Trên trang tệp của GitHub, chọn **Download raw file**.
2. Trên máy đã cài Node-RED, chạy `node-red` rồi mở [trình chỉnh sửa](http://localhost:1880).
3. Chọn **Import → select a file to import**, chọn tệp flow và bấm **Deploy**. Nếu máy đã có flow phục vụ đường dẫn `/nhom11`, dùng bản đã triển khai để tránh trùng đường dẫn.
4. Mở [dashboard Node-RED](http://localhost:1880/nhom11). Các liên kết localhost dùng trên máy đang chạy dịch vụ.

## 6. Tài liệu và nhóm thực hiện

[Báo cáo đầy đủ](nhom11-canh-bao-gas-iot/docs/Nhom11_Canh_bao_Gas_IoT.docx) trình bày thiết kế và bảy kịch bản kiểm thử. Kịch bản gas vượt ngưỡng (TC2) có ảnh dashboard minh họa. Các ca còn lại được mô tả bằng kết quả mong đợi. Nhóm chưa thử nghiệm trên phần cứng thật.

| Thành viên | MSSV |
|---|---|
| Vũ Nguyễn Minh Khôi | 2033230151 |
| Huỳnh Thanh Tùng | 2033230269 |
| Phạm Đoàn Gia Linh | 2033230162 |

**Giảng viên hướng dẫn:** Thầy Võ Hoàng Hải.
