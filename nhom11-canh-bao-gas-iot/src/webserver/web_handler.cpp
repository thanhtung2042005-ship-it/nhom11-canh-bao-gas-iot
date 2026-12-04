#include "web_handler.h"
#include "../firebase/firebase_handler.h"
#include "dashboard.h"
#include "nhom11.h"
#include <ArduinoJson.h>
#include <deque>
#include <mutex>

// ============ DỮ LIỆU CHIA SẺ CHO DASHBOARD ============
static int webGas = 0;
static float webTemp = 0;
static float webHumidity = 0;
static bool webFlame = false;
static bool webValve = true;
static bool webPower = true;
static bool webBuzzer = false;
static bool webFan = false;
static String webMode = "idle";
static String webAlertLevel = "normal";
static String webAlertMsg = "";

static String webModeSetting = "auto";
static bool webControlLocked = false;
static bool webManualOverride = false;
static uint32_t nextCommandId = 0;
static uint32_t lastProcessedCommand = 0;
static bool hasSample = false;
static std::mutex webMutex;

struct WebCommand {
  uint32_t id;
  String device;
  String mode;
  bool state;
};
static std::deque<WebCommand> pendingCommands;

// Con trỏ tới server (để dùng trong handler)
static WebServer *pServer = nullptr;

// ============ HANDLER: GET / — Serve Dashboard HTML ============
void handleRoot() {
  // Tính tổng dung lượng để trả về Content-Length cố định.
  // Không dùng chunked (CONTENT_LENGTH_UNKNOWN) vì Wokwi port-forward
  // có thể reset kết nối khi nhận response chunked.
  size_t total = strlen_P(DASHBOARD_HTML_HEAD) +
                 strlen_P(DASHBOARD_CSS) +
                 strlen_P(DASHBOARD_HTML_BODY) +
                 strlen_P(DASHBOARD_JS) +
                 strlen_P(DASHBOARD_HTML_FOOT);

  pServer->setContentLength(total);
  pServer->send(200, "text/html", "");
  pServer->sendContent_P(DASHBOARD_HTML_HEAD);
  pServer->sendContent_P(DASHBOARD_CSS);
  pServer->sendContent_P(DASHBOARD_HTML_BODY);
  pServer->sendContent_P(DASHBOARD_JS);
  pServer->sendContent_P(DASHBOARD_HTML_FOOT);
}

// ============ HANDLER: GET /api/data — Trả JSON dữ liệu ============
void handleApiData() {
  DynamicJsonDocument doc(1024);

  {
    std::lock_guard<std::mutex> lock(webMutex);
    doc["ready"] = hasSample;
    doc["last_command"] = lastProcessedCommand;
    doc["control_locked"] = webControlLocked;
    doc["manual_override"] = webManualOverride;
    if (hasSample) {
      doc["gas"] = webGas;
      doc["temp"] = webTemp;
      doc["humidity"] = webHumidity;
      doc["flame"] = webFlame;
      doc["valve"] = webValve;
      doc["power"] = webPower;
      doc["buzzer"] = webBuzzer;
      doc["fan"] = webFan;
      doc["mode"] = webMode;
      doc["mode_setting"] = webModeSetting;
      doc["alert_level"] = webAlertLevel;
      doc["alert_msg"] = webAlertMsg;
    }
  }

  // Trạng thái kết nối thật — không hardcode để dashboard phản ánh đúng.
  const bool wifiConnected = (WiFi.status() == WL_CONNECTED);
  doc["wifi_connected"] = wifiConnected;
  doc["wifi_rssi"] = wifiConnected ? WiFi.RSSI() : 0;
  doc["ip"] = WiFi.localIP().toString();
  doc["firebase_configured"] = isFirebaseConfigured();
  doc["firebase_ready"] = isFirebaseReady();
  doc["alarm_acknowledged"] = alarmState.alarmAcknowledged;
  doc["gas_override"] = gasNormalOverride;
  doc["uptime"] = (unsigned long)(millis() / 1000);

  String json;
  serializeJson(doc, json);
  pServer->send(200, "application/json", json);
}

// ============ HANDLER: POST /api/control — Nhận lệnh điều khiển ============
void handleApiControl() {
  if (!pServer->hasArg("plain")) {
    pServer->send(400, "application/json",
                  "{\"ok\":false,\"error\":\"No body\"}");
    return;
  }

  String body = pServer->arg("plain");
  DynamicJsonDocument doc(1024);
  DeserializationError err = deserializeJson(doc, body);

  if (err) {
    pServer->send(400, "application/json",
                  "{\"ok\":false,\"error\":\"Invalid JSON\"}");
    return;
  }

  String device = doc["device"] | "";

  if (device != "mode_setting" && device != "reset_override" &&
      device != "ack_alarm" && device != "reset_to_normal" &&
      device != "valve" && device != "power" && device != "buzzer" && device != "fan") {
    pServer->send(400, "application/json", "{\"ok\":false,\"error\":\"Unknown device\"}");
    return;
  }

  const bool isDevice = (device == "valve" || device == "power" ||
                         device == "buzzer" || device == "fan");
  String mode = doc["mode"] | "";
  if ((isDevice && !doc["state"].is<bool>()) ||
      (device == "mode_setting" && mode != "active" && mode != "idle" && mode != "auto")) {
    pServer->send(400, "application/json", "{\"ok\":false,\"error\":\"Giá trị điều khiển không hợp lệ\"}");
    return;
  }

  const char *error = nullptr;
  int status = 503;
  uint32_t id = 0;
  {
    std::lock_guard<std::mutex> lock(webMutex);
    if (!hasSample)
      error = "{\"ok\":false,\"error\":\"Hệ thống đang khởi động\"}";
    else if (isDevice && webControlLocked) {
      status = 409;
      error = "{\"ok\":false,\"error\":\"Cảnh báo nguy hiểm đang điều khiển thiết bị\"}";
    } else if (pendingCommands.size() >= 8)
      error = "{\"ok\":false,\"error\":\"Hàng đợi điều khiển đầy\"}";
    else {
      id = ++nextCommandId;
      pendingCommands.push_back({id, device, mode, doc["state"] | false});
    }
  }
  if (error)
    pServer->send(status, "application/json", error);
  else
    pServer->send(202, "application/json", String("{\"ok\":true,\"id\":") + id + "}");
}

// Chỉ vòng lặp chính thực thi lệnh và truy cập thiết bị, Firebase.
void processWebControls() {
  std::deque<WebCommand> commands;
  {
    std::lock_guard<std::mutex> lock(webMutex);
    commands.swap(pendingCommands);
  }
  for (const auto &cmd : commands) {
    const bool isDevice = (cmd.device == "valve" || cmd.device == "power" ||
                           cmd.device == "buzzer" || cmd.device == "fan");

    if (cmd.device == "ack_alarm") {
      acknowledgeAlarm();
    } else if (cmd.device == "reset_to_normal") {
      if (gasNormalOverride) {
        // Nhấn lần nữa → theo dõi lại cảm biến gas thật
        gasNormalOverride = false;
        Serial.println("[Control] Dashboard → theo dõi lại cảm biến gas thật");
      } else {
        resetToNormalState();
      }
    } else if (cmd.device == "reset_override") {
      manualOverride = false;
      Serial.println("[Control] Dashboard → khôi phục tự động");
    } else if (cmd.device == "mode_setting") {
      systemModeSetting = cmd.mode;
      manualOverride = false; // chế độ mới phải được áp dụng ngay
      Serial.printf("[Control] Dashboard → chế độ %s\r\n",
                    systemModeSetting.c_str());
    } else if (!criticalCondition) {
      applyManualControl(cmd.device == "valve" ? cmd.state : currentValve,
                         cmd.device == "power" ? cmd.state : currentPower,
                         cmd.device == "buzzer" ? cmd.state : currentBuzzer,
                         cmd.device == "fan" ? cmd.state : currentFan, "Dashboard");
    }
    {
      std::lock_guard<std::mutex> lock(webMutex);
      lastProcessedCommand = cmd.id;
      webManualOverride = manualOverride;
      webModeSetting = systemModeSetting;
      webValve = currentValve;
      webPower = currentPower;
      webBuzzer = currentBuzzer;
      webFan = currentFan;
      webControlLocked = criticalCondition;
    }
    if (isDevice && !criticalCondition) {
      pushDeviceStatus(currentValve, currentPower, currentBuzzer, currentFan);
      pushControlStatus(currentValve, currentPower, currentBuzzer, currentFan);
    }
    if (cmd.device == "reset_to_normal") {
      pushDeviceStatus(currentValve, currentPower, currentBuzzer, currentFan);
      pushSystemStatus(currentMode, currentAlertLevel);
    }
    if (cmd.device == "mode_setting") {
      // Chỉ ghi mode, không ghi đè trạng thái thiết bị đang thực tế
      pushModeSetting(systemModeSetting);
    }
  }

  saveSystemSettingsIfChanged();
}

// ============ KHỞI TẠO WEB SERVER ============
static void serveDashboard(void *) {
  for (;;) {
    pServer->handleClient();
    vTaskDelay(1);
  }
}

bool initWebServer(WebServer &server) {
  pServer = &server;

  // Đăng ký routes
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/data", HTTP_GET, handleApiData);
  server.on("/api/control", HTTP_POST, handleApiControl);

  // CORS header cho API
  server.enableCORS(true);

  // Bắt đầu server
  server.begin();
  if (xTaskCreate(serveDashboard, "dashboard", 8192, nullptr, 1, nullptr) != pdPASS) {
    Serial.println("[WebServer] Thiếu RAM, loop() sẽ phục vụ HTTP sau khởi động.");
    return false;
  }
  Serial.println("[WebServer] Đã khởi động trên port 80");
  Serial.println("[WebServer] Truy cập Dashboard: http://localhost:8180");
  return true;
}

// ============ CẬP NHẬT DỮ LIỆU CHO DASHBOARD ============
void updateWebData(int gas, float temp, float humidity, bool flame, bool valve,
                   bool power, bool buzzer, bool fan, const String &mode,
                   const String &alertLevel, const String &alertMsg) {
  std::lock_guard<std::mutex> lock(webMutex);
  hasSample = true;
  webControlLocked = criticalCondition;
  webManualOverride = manualOverride;
  webModeSetting = systemModeSetting;
  webGas = gas;
  webTemp = temp;
  webHumidity = humidity;
  webFlame = flame;
  webValve = valve;
  webPower = power;
  webBuzzer = buzzer;
  webFan = fan;
  webMode = mode;
  webAlertLevel = alertLevel;
  webAlertMsg = alertMsg;
}
