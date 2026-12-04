#include "firebase_handler.h"
#include "nhom11.h"

// ============ FIREBASE OBJECTS ============
// Sử dụng legacy Firebase library API (tương thích v4.4.x)

#include <Firebase_ESP_Client.h>
#include <addons/RTDBHelper.h>
#include <addons/TokenHelper.h>

FirebaseData fbdo;       // Firebase Data object
FirebaseData fbdoStream; // Firebase Stream object (cho lắng nghe control)
FirebaseAuth auth;       // Firebase Auth
FirebaseConfig config;   // Firebase Config

static bool firebaseReady = false;
static bool firebaseConfigured = false; // Kiểm tra credentials có hợp lệ không
static unsigned long lastPushTime = 0;
static const unsigned long PUSH_INTERVAL = 2000; // Đẩy dữ liệu mỗi 2 giây

// ============ KIỂM TRA CREDENTIALS ============
// Trả về true nếu credentials đã được cấu hình thật (không phải placeholder)
static bool firebaseCredentialsValid() {
  String url = FIREBASE_DATABASE_URL;
  String apiKey = FIREBASE_API_KEY;
  String secret = FIREBASE_DATABASE_SECRET;

  // Kiểm tra placeholder
  if (url.indexOf("YOUR_PROJECT") >= 0) return false;
  if (apiKey.indexOf("YOUR_FIREBASE") >= 0) return false;
  if (secret.indexOf("YOUR_DATABASE") >= 0) return false;
  if (url.length() < 10) return false;

  return true;
}

// ============ TRẠNG THÁI CÔNG KHAI CHO DASHBOARD ============
bool isFirebaseConfigured() { return firebaseConfigured; }

bool isFirebaseReady() {
  // Chỉ coi là sẵn sàng khi đã cấu hình, đã init và Firebase.ready()
  return firebaseConfigured && firebaseReady && Firebase.ready();
}

// Biến lưu lệnh điều khiển mới nhất từ Firebase
static bool ctrlValve = true;
static bool ctrlPower = true;
static bool ctrlBuzzer = false;
static bool ctrlFan = false;
static bool hasNewCommand = false;

// ============ CALLBACK KHI STREAM NHẬN DỮ LIỆU ============
void streamCallback(FirebaseStream data) {
  Serial.println("[Firebase] Stream nhận dữ liệu mới:");
  Serial.print("  Path: ");
  Serial.println(data.dataPath());
  Serial.print("  Type: ");
  Serial.println(data.dataType());

  String path = data.dataPath();

  // Lấy trạng thái thực tế hiện tại trước khi thay đổi 1 thiết bị đơn lẻ
  ctrlValve = currentValve;
  ctrlPower = currentPower;
  ctrlBuzzer = currentBuzzer;
  ctrlFan = currentFan;

  bool deviceChanged = false;
  bool modeChanged = false;

  auto updateBool = [&](bool &target, bool value) {
    if (target != value) {
      target = value;
      deviceChanged = true;
    }
  };

  auto updateMode = [&](const String &value) {
    if (value != "auto" && value != "active" && value != "idle")
      return;
    if (value != systemModeSetting) {
      systemModeSetting = value;
      manualOverride = false; // chế độ mới phải được áp dụng ngay
      modeChanged = true;
    }
  };

  // Nếu nhận toàn bộ node control/ (lần đầu kết nối)
  if (path == "/") {
    FirebaseJson &json = data.to<FirebaseJson>();
    FirebaseJsonData jsonData;

    if (json.get(jsonData, "valve"))
      updateBool(ctrlValve, jsonData.boolValue);
    if (json.get(jsonData, "power"))
      updateBool(ctrlPower, jsonData.boolValue);
    if (json.get(jsonData, "buzzer"))
      updateBool(ctrlBuzzer, jsonData.boolValue);
    if (json.get(jsonData, "fan"))
      updateBool(ctrlFan, jsonData.boolValue);
    if (json.get(jsonData, "mode_setting"))
      updateMode(jsonData.stringValue);
  }
  // Nếu nhận từng giá trị riêng lẻ
  else if (path == "/valve") {
    updateBool(ctrlValve, data.boolData());
  } else if (path == "/power") {
    updateBool(ctrlPower, data.boolData());
  } else if (path == "/buzzer") {
    updateBool(ctrlBuzzer, data.boolData());
  } else if (path == "/fan") {
    updateBool(ctrlFan, data.boolData());
  } else if (path == "/mode_setting" || path == "/mode") {
    updateMode(data.stringData());
    if (modeChanged) {
      Serial.printf("[Firebase] Đổi chế độ vận hành → %s\r\n",
                    systemModeSetting.c_str());
    }
  } else if (path == "/override" || path == "/reset_override") {
    if (!data.boolData()) {
      manualOverride = false;
      Serial.println("[Firebase] Auto mode");
    }
  }

  // Chỉ coi là lệnh mới khi trạng thái thiết bị thực sự thay đổi.
  // Việc này tránh echo /control do chính ESP32 vừa ghi đè lại.
  hasNewCommand = deviceChanged;
  if (hasNewCommand) {
    Serial.printf(
        "[Firebase] Lệnh điều khiển: Valve=%d Power=%d Buzzer=%d Fan=%d\r\n",
        ctrlValve, ctrlPower, ctrlBuzzer, ctrlFan);
  }
}

void streamTimeoutCallback(bool timeout) {
  if (timeout) {
    Serial.println("[Firebase] Stream timeout, đang kết nối lại...");
  }
  if (!fbdoStream.httpConnected()) {
    Serial.println("[Firebase] Stream mất kết nối!");
  }
}

// ============ KHỞI TẠO FIREBASE ============
void initFirebase() {
  // Chưa cấu hình Firebase thật (còn placeholder) → bỏ qua, chỉ in 1 dòng gọn
  // Tránh lỗi SSL + "Invalid Firebase database name"
  if (!firebaseCredentialsValid()) {
    Serial.println("[Firebase] OFF (chưa cấu hình) - bỏ qua.");
    firebaseReady = false;
    firebaseConfigured = false;
    return;
  }

  Serial.println("[Firebase] Đang khởi tạo...");
  firebaseConfigured = true;

  config.api_key = FIREBASE_API_KEY;
  config.database_url = FIREBASE_DATABASE_URL;

  // Sử dụng Database Secret (Legacy Token) để xác thực Firebase RTDB
  config.signer.tokens.legacy_token = FIREBASE_DATABASE_SECRET;
  Serial.println("[Firebase] Đã cấu hình Database Secret");

  // Callback để theo dõi trạng thái token
  config.token_status_callback = tokenStatusCallback; // từ TokenHelper.h

  // Khởi tạo Firebase
  Firebase.begin(&config, &auth);
  Firebase.reconnectNetwork(true);

  // Cấu hình timeout
  fbdo.setBSSLBufferSize(2048, 1024);
  fbdoStream.setBSSLBufferSize(2048, 1024);

  // Chờ Firebase sẵn sàng (tối đa 10 giây)
  unsigned long startWait = millis();
  while (!Firebase.ready() && millis() - startWait < 10000) {
    delay(100);
  }

  if (Firebase.ready()) {
    firebaseReady = true;
    Serial.println("[Firebase] Kết nối thành công!");
    Serial.print("[Firebase] Database URL: ");
    Serial.println(FIREBASE_DATABASE_URL);

    // Khởi tạo node control/ với giá trị mặc định nếu chưa tồn tại
    FirebaseJson controlJson;
    controlJson.set("valve", true);
    controlJson.set("power", true);
    controlJson.set("buzzer", false);
    controlJson.set("fan", false);

    // Chỉ set nếu node chưa tồn tại (dùng get kiểm tra trước)
    if (!Firebase.RTDB.getJSON(&fbdo, "/control")) {
      Firebase.RTDB.setJSON(&fbdo, "/control", &controlJson);
      Serial.println("[Firebase] Đã tạo node control/ mặc định");
    }

    // Bắt đầu stream lắng nghe node control/
    if (Firebase.RTDB.beginStream(&fbdoStream, "/control")) {
      Firebase.RTDB.setStreamCallback(&fbdoStream, streamCallback,
                                      streamTimeoutCallback);
      Serial.println("[Firebase] Stream /control đã bắt đầu");
    } else {
      Serial.print("[Firebase] Lỗi stream: ");
      Serial.println(fbdoStream.errorReason());
    }
  } else {
    Serial.println(
        "[Firebase] KHÔNG THỂ kết nối! Kiểm tra API Key và Database URL.");
  }
}

// ============ ĐẨY DỮ LIỆU SENSOR ============
void pushSensorData(int gasADC, float temp, float humidity, bool flame) {
  if (!firebaseReady || !Firebase.ready())
    return;

  unsigned long now = millis();
  if (now - lastPushTime < PUSH_INTERVAL)
    return;

  lastPushTime = now;

  FirebaseJson sensorJson;
  sensorJson.set("gas", gasADC);
  sensorJson.set("temp", temp);
  sensorJson.set("humidity", humidity);
  sensorJson.set("flame", flame);
  sensorJson.set("timestamp/.sv", "timestamp"); // Server timestamp

  if (Firebase.RTDB.setJSON(&fbdo, "/sensors", &sensorJson)) {
    // Serial.println("[Firebase] Sensor data đã gửi");
  } else {
    Serial.print("[Firebase] Lỗi gửi sensor: ");
    Serial.println(fbdo.errorReason());
  }
}

// ============ ĐẨY TRẠNG THÁI THIẾT BỊ THỰC TẾ ============
void pushDeviceStatus(bool valve, bool power, bool buzzer, bool fan) {
  if (!firebaseReady || !Firebase.ready())
    return;

  FirebaseJson deviceJson;
  deviceJson.set("valve", valve);
  deviceJson.set("power", power);
  deviceJson.set("buzzer", buzzer);
  deviceJson.set("fan", fan);

  Firebase.RTDB.setJSON(&fbdo, "/devices", &deviceJson);
}

// ============ ĐẨY LỆNH ĐIỀU KHIỂN ĐỒNG BỘ CLIENTS ============
void pushControlStatus(bool valve, bool power, bool buzzer, bool fan) {
  if (!firebaseReady || !Firebase.ready())
    return;

  FirebaseJson controlJson;
  controlJson.set("valve", valve);
  controlJson.set("power", power);
  controlJson.set("buzzer", buzzer);
  controlJson.set("fan", fan);
  controlJson.set("mode_setting", systemModeSetting);

  Firebase.RTDB.setJSON(&fbdo, "/control", &controlJson);
}

// Chỉ cập nhật chế độ vận hành, không ghi đè trạng thái 4 thiết bị
void pushModeSetting(const String &mode) {
  if (!firebaseReady || !Firebase.ready())
    return;

  Firebase.RTDB.setString(&fbdo, "/control/mode_setting", mode);
}

// ============ ĐẨY TRẠNG THÁI HỆ THỐNG ============
void pushSystemStatus(const String &mode, const String &alertLevel) {
  if (!firebaseReady || !Firebase.ready())
    return;

  FirebaseJson statusJson;
  statusJson.set("mode", mode);
  statusJson.set("alert_level", alertLevel);
  statusJson.set("mode_setting", systemModeSetting);
  statusJson.set("manual_override", manualOverride);
  statusJson.set("control_locked", criticalCondition);
  statusJson.set("alarm_acknowledged", alarmState.alarmAcknowledged);
  statusJson.set("uptime", (int)(millis() / 1000));

  Firebase.RTDB.setJSON(&fbdo, "/status", &statusJson);
}

// ============ ĐỌC LỆNH ĐIỀU KHIỂN ============
bool checkFirebaseControl(bool &valve, bool &power, bool &buzzer, bool &fan) {
  if (!hasNewCommand)
    return false;

  valve = ctrlValve;
  power = ctrlPower;
  buzzer = ctrlBuzzer;
  fan = ctrlFan;
  hasNewCommand = false;

  return true;
}
