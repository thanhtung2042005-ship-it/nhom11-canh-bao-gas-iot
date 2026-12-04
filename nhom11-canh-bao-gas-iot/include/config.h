#ifndef CONFIG_H
#define CONFIG_H

// ================================================================
//  CẤU HÌNH PHẦN CỨNG & NGƯỠNG — NHÓM 8
// ================================================================

// ============ CHÂN GPIO ============
#define MQ2_PIN 34     // Cảm biến khí gas MQ-2 (Analog)
#define DHT_PIN 4      // Cảm biến nhiệt độ/độ ẩm DHT22
#define FLAME_PIN 15   // Cảm biến lửa hồng ngoại
#define RELAY_VALVE 25 // Relay 1: Van gas
#define RELAY_POWER 26 // Relay 2: Ngắt nguồn điện thiết bị
#define BUZZER_PIN 27  // Còi báo động
#define FAN_LED 13     // LED giả lập quạt thông gió
#define STATUS_LED 14  // LED trạng thái hệ thống

// ============ CẢM BIẾN ============
#define DHT_TYPE DHT22 // Loại cảm biến nhiệt độ

// ============ NGƯỠNG CẢNH BÁO ============
#define GAS_WARN 1000    // Gas cấp 1 (>= 1000 ADC): bật quạt thông gió
#define GAS_DANGER 2000  // Gas cấp 2 (>= 2000 ADC): cắt gas + ngắt điện + còi
#define TEMP_ALARM 60.0  // Nhiệt độ báo động (>= 60.0°C)
#define TEMP_DANGER 67.0 // Nhiệt độ nguy hiểm (>= 67.0°C)

// ============ THỜI GIAN ============
#define SENSOR_INTERVAL 2000            // Đọc cảm biến mỗi 2 giây
#define TELEGRAM_CRITICAL_INTERVAL 60000 // Nhắc lại Telegram khẩn cấp mỗi 60 giây
#define TELEGRAM_WARNING_INTERVAL 15000 // Gửi Telegram cảnh báo mỗi 15 giây

// ============ LCD ============
#define LCD_ADDR 0x27
#define LCD_COLS 16
#define LCD_ROWS 2

#endif
