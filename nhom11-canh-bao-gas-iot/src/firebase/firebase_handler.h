#ifndef FIREBASE_HANDLER_H
#define FIREBASE_HANDLER_H

#include <Arduino.h>
#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "credentials.h"

// ============ CẤU HÌNH FIREBASE ============

// Khởi tạo kết nối Firebase
void initFirebase();

// Đẩy dữ liệu sensor lên Firebase
void pushSensorData(int gasADC, float temp, float humidity, bool flame);

// Đẩy trạng thái thiết bị thực tế lên Firebase (/devices)
void pushDeviceStatus(bool valve, bool power, bool buzzer, bool fan);

// Đẩy lệnh điều khiển lên Firebase node /control để đồng bộ các client
void pushControlStatus(bool valve, bool power, bool buzzer, bool fan);

// Đẩy trạng thái hệ thống lên Firebase (/status)
void pushSystemStatus(const String &mode, const String &alertLevel);

// Đọc lệnh điều khiển từ Firebase, trả về true nếu có lệnh mới
bool checkFirebaseControl(bool &valve, bool &power, bool &buzzer, bool &fan);

// ============ TRẠNG THÁI KẾT NỐI ============
// credentials đã được cấu hình thật hay vẫn là placeholder
bool isFirebaseConfigured();
// Firebase đã sẵn sàng để đọc/ghi hay chưa
bool isFirebaseReady();

// Chỉ đẩy riêng chế độ vận hành, tránh ghi đè trạng thái thiết bị
void pushModeSetting(const String &mode);

#endif
