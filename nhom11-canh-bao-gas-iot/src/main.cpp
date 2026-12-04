#include "credentials.h"
#include "firebase/firebase_handler.h"
#include "nhom11.h"
#include "webserver/web_handler.h"
#include <WebServer.h>
#include <WiFiClientSecure.h>

// ============ ĐỐI TƯỢNG TOÀN CẤU ============
DHT dht(DHT_PIN, DHT_TYPE);
LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);

WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 7 * 3600, 60000);
WebServer server(80);

WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

static bool webTaskRunning = false;

// ============ BIẢN TOÀN CẤU ============
// Sử dụng biến extern từ nhom11.h
// alarmAcknowledged đã được chuyển vào alarmState (xem nhom11.h)
extern String currentMode;
extern String currentAlertLevel;
extern String currentAlertMsg;
extern String systemModeSetting;
extern bool manualOverride;
extern bool currentValve;
extern bool currentPower;
extern bool currentBuzzer;
extern bool currentFan;

// ================================================================
//  SETUP
// ================================================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n===CẢNH BÁO GAS CHÁY THÔNG MINH - NHÓM 11===\n");

  // --- Cấu hình GPIO ---
  pinMode(MQ2_PIN, INPUT);
  pinMode(FLAME_PIN, INPUT);
  pinMode(RELAY_VALVE, OUTPUT);
  pinMode(RELAY_POWER, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(FAN_LED, OUTPUT);
  pinMode(STATUS_LED, OUTPUT);

  // Trạng thái ban đầu: mở van gas, cấp điện bình thường
  digitalWrite(RELAY_VALVE, HIGH);
  digitalWrite(RELAY_POWER, HIGH);
  // Bíp thử 500ms lúc khởi động để kiểm tra còi + volume Wokwi
  Serial.println("[Buzzer] Test bip khoi dong 500ms (2kHz)...");
  Serial.println("[Buzzer] Neu khong nghe: bat am thanh Wokwi (bieu tuong loa) va kiem tra volume may tinh.");
  tone(BUZZER_PIN, 2000, 500);
  delay(550);
  noTone(BUZZER_PIN);
  digitalWrite(FAN_LED, LOW);
  digitalWrite(STATUS_LED, HIGH);

  // --- Khôi phục cấu hình đã lưu (mode, manual override, trạng thái thiết bị) ---
  loadSystemSettings();

  // --- Cảm biến ---
  dht.begin();

  // --- LCD ---
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("IoT Nhom 11");
  lcd.setCursor(0, 1);
  lcd.print("Connecting...");

  // --- WiFi ---
  WiFi.persistent(true);
  WiFi.setAutoReconnect(true);
  // Wokwi: chỉ định kênh 6 để bỏ qua quét mạng, kết nối nhanh hơn
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);
  Serial.print("Đang kết nối WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi đã kết nối thành công!");
  Serial.print("IP Wokwi: ");
  Serial.println(WiFi.localIP());
  webTaskRunning = initWebServer(server);

  // --- SSL cho Telegram ---
  Serial.println("[Telegram] Đang gửi tin nhắn khởi động...");
  secured_client.setInsecure();

  bool startupMsgSent = bot.sendMessage(CHAT_ID, "Hệ thống đã KHỞI ĐỘNG THÀNH CÔNG!", "");
  if (startupMsgSent) {
    Serial.println("[Telegram] ✅ Gửi tin nhắn khởi động THÀNH CÔNG!");
  } else {
    Serial.println("[Telegram] ❌ Gửi tin nhắn khởi động THẤT BẠI!");
    Serial.println("[Telegram] Kiểm tra BOT_TOKEN và CHAT_ID trong credentials.h");
  }

  // ============ BỎ LỆNH TELEGRAM CŨ TỒN ĐỌNG ============
  // Nếu lần chạy trước bị lỗi/reboot khi chưa xử lý, Telegram vẫn giữ lệnh
  // (ví dụ /fireclear). Không xoá thì vừa khởi động bot sẽ tự tắt còi!
  int staleTotal = 0;
  for (int i = 0; i < 5; i++) {
    int n = bot.getUpdates(bot.last_message_received + 1);
    if (n <= 0) break;
    for (int j = 0; j < n; j++) {
      Serial.printf("[Telegram] Bỏ lệnh cũ tồn đọng: '%s'\n",
                    bot.messages[j].text.c_str());
    }
    staleTotal += n;
  }
  if (staleTotal > 0) {
    Serial.printf("[Telegram] Đã bỏ qua %d lệnh cũ (không thực thi).\n", staleTotal);
  }

  // --- NTP ---
  timeClient.begin();

  // --- Firebase ---
  initFirebase();

  // --- Hoàn tất ---
  lcd.clear();
  delay(500);
}

// ================================================================
//  LOOP
// ================================================================
void loop() {
  if (!webTaskRunning)
    server.handleClient();
  processWebControls();

  // --- WiFi reconnect ---
  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastReconnectAttempt = 0;
    if (millis() - lastReconnectAttempt > 5000) {
      lastReconnectAttempt = millis();
      Serial.println("[WiFi] Mất kết nối - đang thử kết nối lại...");
      WiFi.reconnect();
    }
  } else {
    timeClient.update();
  }
  updateStatusLED();

  bool fbValve, fbPower, fbBuzzer, fbFan;
  if (checkFirebaseControl(fbValve, fbPower, fbBuzzer, fbFan)) {
    // Không cho Firebase ghi đè khi đang nguy hiểm
    if (!criticalCondition) {
      applyManualControl(fbValve, fbPower, fbBuzzer, fbFan, "Firebase");
      pushDeviceStatus(currentValve, currentPower, currentBuzzer, currentFan);
    }
  }

  // ============ XỬ LÝ LỆNH TELEGRAM ============
  // Chỉ poll mỗi 1.5 giây để tránh gửi quá nhiều request (Telegram rate-limit 429)
  static unsigned long lastTelegramPoll = 0;
  int numNewMessages = 0;
  if (WiFi.status() == WL_CONNECTED && millis() - lastTelegramPoll >= 1500) {
    lastTelegramPoll = millis();
    numNewMessages = bot.getUpdates(bot.last_message_received + 1);
  }
  
  // DEBUG: Log mỗi 30 giây để biết bot polling còn sống
  static unsigned long lastTelegramPollLog = 0;
  if (millis() - lastTelegramPollLog > 30000) {
    lastTelegramPollLog = millis();
    Serial.printf("[Telegram] Polling OK - last_msg_id=%ld, new=%d\n", 
                  bot.last_message_received, numNewMessages);
  }
  
  if (numNewMessages > 0) {
    Serial.printf("[Telegram] 📩 Nhận được %d tin nhắn mới!\n", numNewMessages);
    for (int i = 0; i < numNewMessages; i++) {
      String text = bot.messages[i].text;
      Serial.printf("[Telegram] Nội dung tin %d: '%s'\n", i, text.c_str());

      // Chuẩn hoá lệnh: bỏ khoảng trắng, không phân biệt HOA/thường,
      // bỏ hậu tố @TenBot khi chat trong group
      String cmd = text;
      cmd.trim();
      cmd.toLowerCase();
      int atPos = cmd.indexOf('@');
      if (atPos > 0) cmd = cmd.substring(0, atPos);

      // Xử lý lệnh /fireclear - Người dùng xác nhận/bỏ qua false alarm
      if (cmd == "/fireclear" || cmd == "fireclear") {
        // ACK chỉ tạm tắt còi/ngừng spam Telegram.
        // KHÔNG mở van gas, KHÔNG cấp lại điện, KHÔNG tắt còi nếu còn lửa.
        alarmState.alarmAcknowledged = true;
        alarmState.telegramAlertSent = false;

        // Không đặt currentAlertLevel = "normal" ở đây:
        // Logic() sẽ cập nhật lại đúng mức nguy hiểm ở chu kỳ kế tiếp.
        manualOverride = false;

        // Cập nhật LCD
        lcd.clear();
        lcd.print("Da nhan dien alarm");
        lcd.setCursor(0, 1);
        lcd.print("Chao duoc xu ly!");
        
        // Gửi xác nhận cho người dùng (kèm giá trị gas hiện tại)
        int gasNow = analogRead(MQ2_PIN);
        bool flameNow = (digitalRead(FLAME_PIN) == LOW);
        String confirmMsg = "✅ Đã xác nhận cảnh báo.\n";
        confirmMsg += "⛽ Gas hiện tại: " + String(gasNow) + " ppm\n";
        if (flameNow) {
          confirmMsg += "🔥 Vẫn còn lửa: còi TIẾP TỤC HÚ để đảm bảo an toàn.\n";
        } else if (gasNow >= GAS_DANGER) {
          confirmMsg += "⚠️ Gas vẫn ở mức NGUY HIỂM: van gas và điện vẫn bị khóa.\n";
        } else {
          confirmMsg += "💡 Hệ thống tiếp tục theo dõi tự động.\n";
        }
        bot.sendMessage(CHAT_ID, confirmMsg, "");
        Serial.println("[Telegram] User xac nhan alarm - khong mo van/dien.");
      }
      
      // ============ XỬ LÝ LỆNH "TẮT CÒI" TỪ THÔNG BÁO ============
      else if (text.indexOf("Tắt còi") >= 0 || cmd.indexOf("tắt còi") >= 0 || cmd.indexOf("tat coi") >= 0) {
        // ACK chỉ tạm tắt còi/ngừng spam Telegram.
        // KHÔNG mở van gas, KHÔNG cấp lại điện, KHÔNG tắt còi nếu còn lửa.
        alarmState.alarmAcknowledged = true;
        alarmState.telegramAlertSent = false;
        manualOverride = false;

        // Đọc giá trị hiện tại trước khi cập nhật còi & thông báo
        int gasNow = analogRead(MQ2_PIN);
        bool flameNow = (digitalRead(FLAME_PIN) == LOW);

        // Cập nhật trạng thái còi qua hàm tập trung (logic.cpp)
        setBuzzerState(flameNow, alarmState.alarmAcknowledged);

        // Không đặt currentAlertLevel = "normal" ở đây:
        // Logic() sẽ cập nhật lại đúng mức nguy hiểm ở chu kỳ kế tiếp.

        // Cập nhật LCD
        lcd.clear();
        lcd.print("Da nhan dien alarm");
        lcd.setCursor(0, 1);
        lcd.print("Chao duoc xu ly!");

        // Gửi xác nhận cho người dùng
        String confirmMsg = "✅ Đã xác nhận tắt còi.\n";
        confirmMsg += "⛽ Gas hiện tại: " + String(gasNow) + " ppm\n";
        if (flameNow) {
          confirmMsg += "🔥 Vẫn còn lửa: còi TIẾP TỤC HÚ để đảm bảo an toàn.\n";
        } else if (gasNow >= GAS_DANGER) {
          confirmMsg += "⚠️ Gas vẫn cao: van gas và điện vẫn bị khóa.\n";
        } else {
          confirmMsg += "💡 Hệ thống quay về chế độ tự động theo dõi.\n";
        }
        bot.sendMessage(CHAT_ID, confirmMsg, "");
        Serial.println("[Telegram] User tat coi - chi ack, khong mo van/dien.");
      }
      
      // Tùy chọn: Lệnh /fireack ngắn gọn
      else if (cmd == "/fireack" || cmd == "fireack") {
        alarmState.alarmAcknowledged = true;
        bot.sendMessage(CHAT_ID, "⚠️ Alarm already acknowledged. He thong dang xu ly tai nguyen.", "");
      }

      // Test còi thủ công (1 giây) - dùng non-blocking delay
      else if (cmd == "/testbuzzer" || cmd == "testbuzzer") {
        Serial.println("[Telegram] Test còi 1 giây...");
        tone(BUZZER_PIN, 2000);
        static unsigned long testBuzzerStart = 0;
        if (testBuzzerStart == 0) {
          testBuzzerStart = millis();
        }
        if (millis() - testBuzzerStart < 1000) {
          // Vẫn bật còi trong 1 giây nhưng không block luồng
        } else {
          noTone(BUZZER_PIN);
          testBuzzerStart = 0;
        }
        // Nếu đang nguy hiểm (đặc biệt còn lửa) thì bật lại còi
        bool flameNow = (digitalRead(FLAME_PIN) == LOW);
        if ((currentAlertLevel == "danger" || currentAlertLevel == "emergency") &&
            (flameNow || !alarmState.alarmAcknowledged)) {
          tone(BUZZER_PIN, 2000);
        }
        bot.sendMessage(CHAT_ID, "🔊 Đã test còi 1 giây.\nNếu không nghe: kiểm tra âm thanh Wokwi (biểu tượng loa) và loa máy tính.", "");
      }
    }
  }

  // Lưu cấu hình khi có thay đổi (mode, manual override, trạng thái thiết bị)
  saveSystemSettingsIfChanged();

  // Đọc cảm biến mỗi chu kỳ loop - ESP32 nhanh enough (MQ2 + DHT chỉ vài ms)
  // Loại early return để đảm bảo Logic luôn chạy mỗi loop
  bool activeMode = isActiveMode(timeClient);
  int gasADC = analogRead(MQ2_PIN);

  // ============ OVERRIDE GAS TỪ DASHBOARD ============
  // Khi người dùng nhấn "Trở về Bình thường": coi gas = 0 ppm
  // (bỏ qua cảm biến đang cao). Tự kết thúc khi cảm biến thật an toàn.
  if (gasNormalOverride) {
    if (gasADC < GAS_WARN) {
      gasNormalOverride = false;
      Serial.println("[Gas] Cam bien gas da tro lai binh thuong - ket thuc override.");
    } else {
      gasADC = 0;
    }
  }

  float temp = dht.readTemperature();
  float humidity = dht.readHumidity();
  bool flame = (digitalRead(FLAME_PIN) == LOW);

  if (isnan(temp))
    temp = 0;
  float gasPPM = adcToPPM(gasADC);

  Serial.printf("[%s | Gas:%d ppm | Temp:%.1fC | Lửa:%s | Ack:%d | Còi:%d | %s]\r\n",
                activeMode ? "Active" : "Idle", (int)gasPPM, temp,
                flame ? "CÓ" : "KHÔNG",
                alarmState.alarmAcknowledged ? 1 : 0,
                currentBuzzer ? 1 : 0,
                currentAlertLevel.c_str());

  lcd.setCursor(0, 0);
  if (gasPPM < 10.0f) {
    lcd.print("G:");
    lcd.print(gasPPM, 1);
    lcd.print("p T:");
    lcd.print(temp, 1);
    lcd.print("C ");
  } else {
    lcd.print("G:");
    lcd.print((int)gasPPM);
    lcd.print("p T:");
    lcd.print(temp, 1);
    lcd.print("C ");
  }

  Logic(gasADC, temp, flame, activeMode, lcd, bot, CHAT_ID);

  updateWebData((int)gasPPM, temp, humidity, flame, currentValve, currentPower,
                currentBuzzer, currentFan, currentMode, currentAlertLevel,
                currentAlertMsg);

  pushSensorData((int)gasPPM, temp, humidity, flame);
  pushDeviceStatus(currentValve, currentPower, currentBuzzer, currentFan);
  pushSystemStatus(currentMode, currentAlertLevel);
}
