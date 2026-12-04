#ifndef NHOM11_H
#define NHOM11_H

// ================================================================
//  Khai báo biến global, hàm dùng chung giữa các module.
// ================================================================

#include <Arduino.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <WiFi.h>
#include <UniversalTelegramBot.h>
#include "config.h"

// ============ TRẠNG THÁI THIẾT BỊ (chia sẻ giữa các module) ============
extern bool currentValve;
extern bool currentPower;
extern bool currentBuzzer;
extern bool currentFan;

// ============ CẤU HÌNH STATE CẢNH BÁO (Quản lý đồng bộ) ============
// Centralized state để tránh biến flameWasDetected tách rời giữa main.cpp & logic.cpp
typedef struct {
    bool flameWasDetected;      // Trạng thái phát hiện lửa trước đó
    bool alarmAcknowledged;     // Người dùng đã nhan dien alarm chưa
    bool telegramAlertSent;     // Đã gửi telegram cho sự kiện hiện tại
    unsigned long lastCriticalTime; // Thời gian gửi telegram cấp nhất
    unsigned long lastWarningTime;  // Thời gian gửi telegram cảnh báo
} AlarmStateT;

// Khai báo state cẩn thår
extern AlarmStateT alarmState;

// ============ TRẠNG THÁI HỆ THỐNG ============
extern String currentMode;       // "active" hoặc "idle"
extern String currentAlertLevel; // "normal", "warning", "danger", "emergency"
extern String currentAlertMsg;   // Thông điệp cảnh báo
extern String systemModeSetting; // "auto", "active", "idle" (chế độ cài đặt)

// ============ MANUAL OVERRIDE ============
extern bool manualOverride;
extern bool criticalCondition;

// ============ OVERRIDE GAS VỀ BÌNH THƯỜNG (từ Dashboard) ============
// true = bỏ qua cảm biến gas thật, coi như gas = 0 ppm.
// Tự động tắt khi cảm biến thật xuống dưới GAS_WARN.
extern bool gasNormalOverride;

// ============ XÁC NHẬN CHÁY BỎ QUA/NHẬN DIÊN ============
// (Đã được bao bọc trong AlarmStateT, giữ lại cho tương thích ngược)
// extern bool alarmAcknowledged;

// ============ KHAI BÁO HÀM ============

// Quy đổi giá trị ADC thô sang đơn vị PPM
float adcToPPM(int adc);

// Kiểm tra khung giờ vận hành (ca nấu)
bool isActiveMode(NTPClient &timeClient);

// Xử lý logic cảnh báo đa cấp
void Logic(
    int gasADC, float temp, bool flame, bool activeMode,
    LiquidCrystal_I2C &lcd,
    UniversalTelegramBot &bot, String chatId);

// Áp dụng lệnh điều khiển thiết bị + bật Manual Override
void applyManualControl(bool valve, bool power, bool buzzer, bool fan, const char *source);

// Điều khiển trực tiếp thiết bị (public - dùng được từ main.cpp)
void setDevices(bool valve, bool power, bool buzzer, bool fan);

// Cập nhật LED trạng thái real-time trong main loop
void updateStatusLED();

// Cập nhật còi an toàn: có lửa → luôn hú; chưa xác nhận → hú
void setBuzzerState(bool flameDetected, bool acknowledged);

// ============ LƯU / KHÔI PHỤC CẤU HÌNH (NVS) ============
// Lưu chế độ vận hành, manual override và trạng thái 4 thiết bị.
void loadSystemSettings();
void saveSystemSettingsIfChanged();

// Xác nhận cảnh báo từ Dashboard hoặc Telegram.
// Chỉ dừng nhắc Telegram / tắt còi khi không còn lửa; vẫn giữ khóa gas/điện.
void acknowledgeAlarm();

// Đưa hệ thống về trạng thái bình thường (gas = 0, thiết bị an toàn).
void resetToNormalState();

#endif
