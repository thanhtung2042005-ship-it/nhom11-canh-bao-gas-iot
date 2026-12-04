# 🛡️ Hệ thống IoT cảnh báo rò rỉ khí gas và giám sát chất lượng không khí

**Nhóm 11 · Môn Internet of Things · Trường Đại học Công Thương TP.HCM**

Nếu khí gas rò rỉ khi người dùng đang ở ngoài khu bếp, hệ thống có thể phát hiện và phản ứng như thế nào? Nhóm 11 xây dựng mô hình trên Wokwi để tìm hiểu bài toán này. ESP32 theo dõi tín hiệu gas, nhiệt độ và lửa, điều khiển các thiết bị cảnh báo tại chỗ và hiển thị trạng thái lên dashboard.

[📄 Báo cáo Word](nhom11-canh-bao-gas-iot/docs/Nhom11_Canh_bao_Gas_IoT.docx) · [📊 Slide thuyết trình](nhom11-canh-bao-gas-iot/docs/Nhom_11.pptx) · [💻 Mã nguồn](nhom11-canh-bao-gas-iot/src) · [▶️ Hướng dẫn chạy mô phỏng](nhom11-canh-bao-gas-iot/README.md#chạy-mô-phỏng-trong-visual-studio-code)

## 📸 Kết quả mô phỏng

![Dashboard của Nhóm 11 khi tín hiệu gas đạt mức nguy hiểm](nhom11-canh-bao-gas-iot/images/dashboard.jpg)

*Hình 1. Dashboard khi tín hiệu gas đạt mức nguy hiểm. Có thể đối chiếu mức cảnh báo với trạng thái van gas, nguồn điện và còi ngay trên giao diện.*

## 📚 Cơ sở lý thuyết

### 1. Từ tín hiệu MQ-2 đến giá trị ADC

MQ-2 là cảm biến nhạy với một số loại khí dễ cháy và khói. Khi môi trường quanh cảm biến thay đổi, điện áp ở đầu ra analog cũng thay đổi. ESP32 dùng bộ chuyển đổi tương tự sang số (**ADC**) để đọc điện áp này thành một giá trị số. Chương trình so sánh giá trị vừa đọc với các ngưỡng đã cấu hình để chọn mức cảnh báo.

**Cách đọc kết quả của nhóm:** 1.000 và 2.000 là hai ngưỡng ADC dùng trong mô phỏng. Đơn vị ppm biểu thị nồng độ theo phần triệu. Muốn quy đổi số đọc ADC sang ppm, cần hiệu chuẩn cảm biến. Trong phiên bản hiện tại, hàm `adcToPPM()` trả lại giá trị ADC ban đầu, vì vậy nhãn ppm trên dashboard chỉ mang tính minh họa.

### 2. Vai trò của nhiệt độ, độ ẩm và tín hiệu lửa

| Đầu vào | Hệ thống sử dụng như thế nào? |
| --- | --- |
| 🌡️ Nhiệt độ từ DHT22 | ESP32 so sánh nhiệt độ với ngưỡng đã đặt. Nhiệt độ cao có thể kích hoạt cảnh báo ngay cả khi tín hiệu gas còn thấp. |
| 💧 Độ ẩm từ DHT22 | Dashboard hiển thị độ ẩm để người dùng theo dõi điều kiện môi trường trong khu vực giám sát. |
| 🔥 Tín hiệu lửa | Nhóm dùng công tắc trên Wokwi để giả lập tình huống phát hiện lửa. Khi có tín hiệu này, chương trình ưu tiên xử lý khẩn cấp. |

### 3. Xử lý tại chỗ và giám sát từ xa

Trong mô hình IoT này, **xử lý tại biên** nghĩa là ESP32 tự đọc cảm biến, xét điều kiện và điều khiển các đầu ra. Ví dụ, quyết định kích hoạt còi khi gas đạt mức nguy hiểm được thực hiện ngay trên ESP32.

Phần giám sát cho phép người dùng theo dõi điều gì đã xảy ra. ESP32 phục vụ giao diện dashboard để hiển thị số đo và trạng thái thiết bị. Khi đã cấu hình kết nối, Firebase Realtime Database tiếp nhận dữ liệu, còn Telegram Bot gửi thông báo cảnh báo đến người dùng.

## 🚦 Hệ thống phản ứng thế nào khi gas tăng?

Bảng dưới xét trường hợp hệ thống đang ở **chế độ hoạt động**, nhiệt độ bình thường và chưa phát hiện lửa.

| Tín hiệu MQ-2 | Trạng thái | Phản ứng trong mô phỏng |
| --- | --- | --- |
| Dưới 1.000 ADC | 🟢 Bình thường | Van gas mở, nguồn điện được cấp, còi tắt. |
| Từ 1.000 đến dưới 2.000 ADC | 🟡 Cảnh báo | Bật quạt thông gió. Đèn LED trên mạch biểu thị quạt đang chạy. |
| Từ 2.000 ADC trở lên | 🔴 Nguy hiểm | Kích hoạt còi và điều khiển hai relay để mô phỏng đóng van gas, ngắt nguồn điện. |

**Ví dụ:** Khi tín hiệu tăng lên 1.500 ADC, mô hình bật quạt. Nếu tín hiệu tiếp tục tăng và chạm 2.000 ADC, hệ thống chuyển sang mức nguy hiểm. Tình huống ở Hình 1 minh họa mức cảnh báo này.

## 🔌 Mạch mô phỏng trên Wokwi

![Sơ đồ kết nối ESP32 với các cảm biến và thiết bị cảnh báo trên Wokwi](nhom11-canh-bao-gas-iot/images/mach-wokwi.png)

*Hình 2. Để theo dõi luồng xử lý trên sơ đồ, bắt đầu từ MQ-2, lần theo dây tín hiệu đến ESP32, sau đó quan sát các đầu ra nối với còi và relay.*

## 🧪 Phạm vi thử nghiệm

Nhóm thực hiện đề tài trên Wokwi. Ảnh dashboard ghi nhận tình huống gas vượt ngưỡng trong mô phỏng. Mô hình hiện theo dõi tín hiệu gas, nhiệt độ, độ ẩm và lửa. Việc hiệu chuẩn MQ-2, thử nghiệm trên phần cứng thật và bổ sung cảm biến bụi mịn PM2.5 là các hướng phát triển tiếp theo.

## 🗂️ Đối chiếu với mã nguồn

| Muốn tìm hiểu | Mở tệp |
| --- | --- |
| Nhóm đặt ngưỡng gas và nhiệt độ ở đâu? | [include/config.h](nhom11-canh-bao-gas-iot/include/config.h) |
| ESP32 quyết định bật còi, quạt và relay như thế nào? | [src/logic.cpp](nhom11-canh-bao-gas-iot/src/logic.cpp) |
| Dashboard hiển thị dữ liệu ra sao? | [src/webserver](nhom11-canh-bao-gas-iot/src/webserver) |
| ESP32 đồng bộ dữ liệu với Firebase như thế nào? | [src/firebase](nhom11-canh-bao-gas-iot/src/firebase) |

## 👥 Nhóm thực hiện

| Thành viên | Mã số sinh viên |
| --- | --- |
| Vũ Nguyễn Minh Khôi | 2033230151 |
| Huỳnh Thanh Tùng | 2033230269 |
| Phạm Đoàn Gia Linh | 2033230162 |

**Giảng viên hướng dẫn:** Thầy Võ Hoàng Hải
