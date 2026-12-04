// ================================================================
//  LOGIC CẢNH BÁO ĐA CẤP — NHÓM 11
//  Xử lý các kịch bản: Emergency → Danger → ManualOverride → Warning → Normal
// ================================================================

#include "nhom11.h"
#include <Preferences.h>

// ============ BIẢN NỘI BỐ ============
static unsigned long lastCriticalTelegramTime = 0;
static unsigned long lastWarningTelegramTime = 0;

// ============ ĐỊNH NGHĨA ALARM STATE (BẮT BUỘC) ============
// Biến này được khai báo extern trong nhom11.h, cần định nghĩa ở đây
AlarmStateT alarmState = {
    false,  // flameWasDetected
    false,  // alarmAcknowledged
    false,  // telegramAlertSent
    0,      // lastCriticalTime
    0       // lastWarningTime
};

// Sử dụng centralized state từ nhom11.h thay vì biến static tách rời
// alarmState.flameWasDetected - duy trì trạng thái qua các vòng lặp loop()
// alarmState.alarmAcknowledged - kiểm soát việc gửi telegram tiếp theo
// alarmState.telegramAlertSent - kiểm soát việc gửi telegram trong handle* functions

// ============ BIẢN GLOBAL ============
bool currentValve = true;
bool currentPower = true;
bool currentBuzzer = false;
bool currentFan = false;
String currentMode = "idle";
String currentAlertLevel = "normal";
String currentAlertMsg = "";
String systemModeSetting = "auto"; // "auto", "active", "idle"
bool manualOverride = false;
bool criticalCondition = false;
bool gasNormalOverride = false; // Dashboard: coi gas = 0 ppm cho đến khi cảm biến thật an toàn

// ================================================================
//  HÀM TIỆN ÍCH PHẦN CỨNG & THỜI GIAN
// ================================================================

float adcToPPM(int adc)
{
    return (float)adc;
}

bool isActiveMode(NTPClient &timeClient)
{
    if (systemModeSetting == "active") return true;
    if (systemModeSetting == "idle") return false;

    int totalMinutes = timeClient.getHours() * 60 + timeClient.getMinutes();
    bool session1 = (totalMinutes >= 360 && totalMinutes <= 810);  // 6:00 – 13:30
    bool session2 = (totalMinutes >= 990 && totalMinutes <= 1230); // 16:30 – 20:30
    return (session1 || session2);
}

void updateStatusLED()
{
    unsigned long now = millis();
    if (currentAlertLevel == "emergency")
        digitalWrite(STATUS_LED, (now / 200) % 2);
    else if (currentAlertLevel == "danger")
        digitalWrite(STATUS_LED, (now / 100) % 2);
    else if (currentAlertLevel == "warning")
        digitalWrite(STATUS_LED, (now / 500) % 2);
    else
        digitalWrite(STATUS_LED, HIGH);
}

void setDevices(bool valve, bool power, bool buzzer, bool fan)
{
    digitalWrite(RELAY_VALVE, valve ? HIGH : LOW);
    digitalWrite(RELAY_POWER, power ? HIGH : LOW);
    if (buzzer)
    {
        // 2 kHz: cao và xuyên hơn 1 kHz, dễ nghe hơn trên buzzer piezo nhỏ
        tone(BUZZER_PIN, 2000);
    }
    else
    {
        // LUÔN gọi noTone() khi buzzer=false, bất kể currentBuzzer
        // Tránh trường hợp state desync khiến còi không tắt
        noTone(BUZZER_PIN);
    }
    if (buzzer != currentBuzzer)
    {
        Serial.printf("[Buzzer] %s\n", buzzer ? "BẬT" : "TẮT");
    }
    digitalWrite(FAN_LED, fan ? HIGH : LOW);

    currentValve = valve;
    currentPower = power;
    currentBuzzer = buzzer;
    currentFan = fan;
}

// ================================================================
//  ĐIỀU KHIỂN CÒI BÁO ĐỘNG - TRổ CENTRALIZED
// ================================================================
// Hàm này quản lý trạng thái còi an toàn:
// - Nếu có lửa → CÓ PHẢI CÓ CÒI (không bao giờ tắt)
// - Nếu chưa acknowledge → CÓ CÒI (chống spam Telegram)
// - Ngược lại → TẮT còi
// - Có hiệu ứng nhấp nháy khi đã acknowledge nhưng vẫn có lửa
void setBuzzerState(bool flameDetected, bool acknowledged)
{
    // Quyết định còi ON hay OFF
    bool shouldSound = flameDetected || !acknowledged;

    // Chỉ thay đổi khi trạng thái thay đổi
    if (shouldSound != currentBuzzer)
    {
        if (shouldSound)
        {
            tone(BUZZER_PIN, 2000);
            Serial.println("[Buzzer] BẬT (an toàn - có lửa/chưa acknowledge)");
        }
        else
        {
            noTone(BUZZER_PIN);
            Serial.println("[Buzzer] TẮT (an toàn)");
        }
        currentBuzzer = shouldSound;
    }

    // Hiệu ứng nhấp nháy khi: đã acknowledge NhƯƉNG còi nhưng vẫn có lửa
    // Giúp người dùng biết hệ thống vẫn đang monitor mà còi không gây phiền toạc liên tục
    if (shouldSound && acknowledged && flameDetected)
    {
        static unsigned long lastToggle = 0;
        unsigned long now = millis();
        if (now - lastToggle > 100) // 100ms nhấp nháy
        {
            lastToggle = now;
            noTone(BUZZER_PIN);
            tone(BUZZER_PIN, 2000);
        }
    }
}

// ================================================================
//  LƯU / KHÔI PHỤC CẤU HÌNH BẰNG NVS
// ================================================================
static Preferences systemPrefs;
static bool settingsLoaded = false;
static String savedMode = "auto";
static bool savedManual = false;
static bool savedValve = true;
static bool savedPower = true;
static bool savedBuzzer = false;
static bool savedFan = false;

void loadSystemSettings()
{
    systemPrefs.begin("system", true);
    String mode = systemPrefs.getString("mode", "auto");
    bool manual = systemPrefs.getBool("manual", false);
    bool valve = systemPrefs.getBool("valve", true);
    bool power = systemPrefs.getBool("power", true);
    bool buzzer = systemPrefs.getBool("buzzer", false);
    bool fan = systemPrefs.getBool("fan", false);
    systemPrefs.end();

    // Chỉ chấp nhận 3 chế độ hợp lệ
    if (mode != "auto" && mode != "active" && mode != "idle")
        mode = "auto";

    systemModeSetting = mode;
    manualOverride = manual;

    savedMode = mode;
    savedManual = manual;
    savedValve = valve;
    savedPower = power;
    savedBuzzer = buzzer;
    savedFan = fan;
    settingsLoaded = true;

    if (manualOverride)
    {
        // Khôi phục trạng thái thủ công sau khi reboot.
        // Logic() sẽ kiểm tra an toàn lại ở chu kỳ cảm biến đầu tiên.
        setDevices(valve, power, buzzer, fan);
        Serial.printf("[NVS] Khoi phuc manual override: Valve=%d Power=%d Buzzer=%d Fan=%d\r\n",
                      valve, power, buzzer, fan);
    }
    Serial.printf("[NVS] Che do khoi dong: %s | Manual=%d\r\n",
                  systemModeSetting.c_str(), manualOverride ? 1 : 0);
}

void saveSystemSettingsIfChanged()
{
    if (!settingsLoaded)
        return;

    if (systemModeSetting == savedMode && manualOverride == savedManual &&
        currentValve == savedValve && currentPower == savedPower &&
        currentBuzzer == savedBuzzer && currentFan == savedFan)
        return;

    systemPrefs.begin("system", false);
    systemPrefs.putString("mode", systemModeSetting);
    systemPrefs.putBool("manual", manualOverride);
    systemPrefs.putBool("valve", currentValve);
    systemPrefs.putBool("power", currentPower);
    systemPrefs.putBool("buzzer", currentBuzzer);
    systemPrefs.putBool("fan", currentFan);
    systemPrefs.end();

    savedMode = systemModeSetting;
    savedManual = manualOverride;
    savedValve = currentValve;
    savedPower = currentPower;
    savedBuzzer = currentBuzzer;
    savedFan = currentFan;

    Serial.printf("[NVS] Da luu: Mode=%s Manual=%d Valve=%d Power=%d Buzzer=%d Fan=%d\r\n",
                  systemModeSetting.c_str(), manualOverride ? 1 : 0,
                  currentValve, currentPower, currentBuzzer, currentFan);
}

void acknowledgeAlarm()
{
    alarmState.alarmAcknowledged = true;
    alarmState.telegramAlertSent = false;
    manualOverride = false;
    Serial.println("[Alarm] Da xac nhan canh bao tu Dashboard/Telegram.");
}

// ================================================================
//  TRỞ VỀ TRẠNG THÁI BÌNH THƯỜNG (từ Dashboard)
// ================================================================
// - Bật override: coi khí gas = 0 ppm (bỏ qua cảm biến đang cao)
// - Hủy manual override, xóa trạng thái cảnh báo để sự cố mới được báo lại
// - Khôi phục thiết bị an toàn nếu không còn điều kiện nguy hiểm
// - Override tự tắt khi cảm biến gas thật xuống dưới GAS_WARN
void resetToNormalState()
{
    gasNormalOverride = true;
    manualOverride = false;
    alarmState.alarmAcknowledged = false;
    currentAlertLevel = "normal";
    currentAlertMsg = "";

    if (!criticalCondition)
    {
        // Mở van gas, cấp điện trở lại, tắt còi và quạt
        setDevices(true, true, false, false);
    }

    Serial.println("[Control] Da dua gas ve trang thai binh thuong (override).");
}

void applyManualControl(bool valve, bool power, bool buzzer, bool fan, const char *source)
{
    if (currentAlertLevel == "emergency" || currentAlertLevel == "danger")
    {
        if (valve) valve = false;
        if (power) power = false;
        // Không cho phép tắt còi khi vẫn còn nguy hiểm
        buzzer = true;
        Serial.println("[Control] SAFETY GUARD: Giữ khóa gas/điện và bật còi vì đang nguy hiểm!");
    }

    setDevices(valve, power, buzzer, fan);
    manualOverride = true;

    Serial.printf("[Control] %s → Valve=%d Power=%d Buzzer=%d Fan=%d\r\n",
                  source, valve, power, buzzer, fan);
}

// ================================================================
//  SUB-HANDLERS CHO TỪNG KỊCH BẢN CẢNH BÁO
// ================================================================

static void handleEmergency(int gasADC, float temp, bool flame, LiquidCrystal_I2C &lcd, UniversalTelegramBot &bot, String chatId, unsigned long now)
{
    manualOverride = false;
    static bool ackLogged = false;

    // Luôn giữ đúng mức nguy hiểm để dashboard và safety guard biết
    currentAlertLevel = "emergency";
    currentAlertMsg = "NGUY HIỂM NGOÀI CA NẤU! Đã cắt gas + ngắt điện";

    // Luôn khóa van + cắt điện + bật quạt.
    // Còi: nếu còn lửa thì LUÔN hú, kể cả đã /fireclear.
    bool mustSound = flame || !alarmState.alarmAcknowledged;
    setDevices(false, false, mustSound, true);
    // Cập nhật trạng thái còi an toàn (phân tách logic khỏi setDevices)
    setBuzzerState(flame, alarmState.alarmAcknowledged);

    // CHỈ GỬI Telegram nếu chưa được acknowledge (dùng centralized alarmState)
    if (!alarmState.alarmAcknowledged)
    {
        ackLogged = false;
        Serial.println("[EMERGENCY] Sự cố ngoài ca nấu!");

        alarmState.telegramAlertSent = true;

        lcd.setCursor(0, 1);
        lcd.print(">NGOAI CA NAU!<  ");

        if (!flame && (lastCriticalTelegramTime == 0 ||
                       now - lastCriticalTelegramTime >= TELEGRAM_CRITICAL_INTERVAL))
        {
            String msg = "🔥 [KHẨN BÁO: SỰ CỐ NGOÀI CA NẤU!] 🚨\n";
            msg += "⚠️ MỨC CẢNH BÁO: Emergency (Khẩn cấp)\n";
            msg += "🔥 LỬA: " + String(flame ? "CÓ" : "Không") + "\n";
            msg += "⛽ Gas: " + String(adcToPPM(gasADC), 1) + " ppm\n";
            msg += "🌡️ Nhiệt: " + String(temp, 1) + "°C\n";
            msg += String("🤖 Chế độ: ") + (systemModeSetting == "active" ? "Ca nấu" : (systemModeSetting == "idle" ? "Ngoài ca nấu" : "Tự động")) + "\n";
            msg += "🔒 Trạng thái: Van khóa + Điện cắt + còi bíp\n";
            msg += "🚨 **GỬI /FIRECLEAR ĐỂ TẮT CẢNH BÁO** 🚨\n";
            bot.sendMessage(chatId, msg, "");
            lastCriticalTelegramTime = now;
            alarmState.telegramAlertSent = true;
        }
    }
    else if (!ackLogged)
    {
        Serial.println(flame ? "[EMERGENCY] Đã xác nhận nhưng vẫn còn lửa - còi vẫn hú!"
                              : "[EMERGENCY] Đã xác nhận - còi tắt, chờ gas/lửa giảm.");
        ackLogged = true;
        lcd.setCursor(0, 1);
        lcd.print(flame ? "CON CO LUA!     " : "Cho gas giam... ");
    }
}

static void handleDanger(int gasADC, float temp, bool flame, LiquidCrystal_I2C &lcd, UniversalTelegramBot &bot, String chatId, unsigned long now)
{
    manualOverride = false;
    static bool ackLogged = false;

    // Luôn giữ đúng mức nguy hiểm để dashboard và safety guard biết
    currentAlertLevel = "danger";
    currentAlertMsg = "SỰ CỐ NGHIÊM TRỌNG! Gas cấp 2 hoặc phát hiện lửa";

    // Luôn khóa van + cắt điện + bật quạt.
    // Còi: nếu còn lửa thì LUÔN hú, kể cả đã /fireclear.
    bool mustSound = flame || !alarmState.alarmAcknowledged;
    setDevices(false, false, mustSound, true);
    // Cập nhật trạng thái còi an toàn (phân tách logic khỏi setDevices)
    setBuzzerState(flame, alarmState.alarmAcknowledged);

    // CHỈ GỬI Telegram nếu chưa được acknowledge (dùng centralized alarmState)
    if (!alarmState.alarmAcknowledged)
    {
        ackLogged = false;
        Serial.println("[DANGER] Sự cố trong ca nấu!");

        alarmState.telegramAlertSent = true;

        lcd.setCursor(0, 1);
        lcd.print(">NGUY HIEM C2!<  ");

        if (!flame && (lastCriticalTelegramTime == 0 ||
                       now - lastCriticalTelegramTime >= TELEGRAM_CRITICAL_INTERVAL))
        {
            String msg = "🚨 [KHẨN BÁO: SỰ CỐ TRONG CA NẤU!] 🚨\n";
            msg += "⚠️ MỨC CẢNH BÁO: Danger (Cấp 2)\n";
            msg += "🔥 LỬA: " + String(flame ? "CÓ" : "Không") + "\n";
            msg += "⛽ Gas: " + String(adcToPPM(gasADC), 1) + " ppm\n";
            msg += "🌡️ Nhiệt: " + String(temp, 1) + "°C\n";
            msg += String("🤖 Chế độ: ") + (systemModeSetting == "active" ? "Ca nấu" : (systemModeSetting == "idle" ? "Ngoài ca nấu" : "Tự động")) + "\n";
            msg += "🔒 Trạng thái: Van khóa + Điện cắt + còi bíp\n";
            msg += "🚨 **GỬI /FIRECLEAR ĐỂ TẮT CẢNH BÁO** 🚨\n";
            bot.sendMessage(chatId, msg, "");
            lastCriticalTelegramTime = now;
            alarmState.telegramAlertSent = true;
        }
    }
    else if (!ackLogged)
    {
        Serial.println(flame ? "[DANGER] Đã xác nhận nhưng vẫn còn lửa - còi vẫn hú!"
                              : "[DANGER] Đã xác nhận - còi tắt, chờ gas/lửa giảm.");
        ackLogged = true;
        lcd.setCursor(0, 1);
        lcd.print(flame ? "CON CO LUA!     " : "Cho gas giam... ");
    }
}

static void handleManualOverrideScenario(int gasADC, float temp, bool flame, bool activeMode, LiquidCrystal_I2C &lcd, UniversalTelegramBot &bot, String chatId, unsigned long now)
{
    bool hasWarn = activeMode && (gasADC >= GAS_WARN || temp >= TEMP_ALARM);

    currentAlertLevel = hasWarn ? "warning" : "normal";
    currentAlertMsg = hasWarn ? "Gas/Nhiệt cấp 1 - ĐIỀU KHIỂN THỦ CÔNG" : "ĐIỀU KHIỂN THỦ CÔNG";

    // Cập nhật trạng thái còi khi đang manual override
    // - Nếu có lửa → còi hú; Ngược lại → tắt
    setBuzzerState(flame, alarmState.alarmAcknowledged);

    lcd.setCursor(0, 1);
    lcd.print(hasWarn ? "C1:MANUAL CTRL  " : "MANUAL CONTROL  ");

    if (hasWarn && !alarmState.telegramAlertSent && !alarmState.alarmAcknowledged)
    {
        if (lastWarningTelegramTime == 0 ||
            now - lastWarningTelegramTime >= TELEGRAM_WARNING_INTERVAL)
        {
            String msg = "⚠️ [CẢNH BÁO CẤP 1]\n";
            msg += "🔹 MỨC: Gas/Nhiệt cấp 1\n";
            msg += "⛽ Gas: " + String(adcToPPM(gasADC), 1) + " ppm\n";
            msg += "🌡️ Nhiệt: " + String(temp, 1) + "°C\n";
            msg += "💨 Trạng thái: Bật quạt thông gió\n";
            msg += String("🤖 Chế độ: ") + (activeMode ? "Ca nấu" : "Ngoài ca nấu") + "\n";
            msg += "🚨 **GỬI /FIRECLEAR ĐỂ TẮT CẢNH BÁO**\n";
            bot.sendMessage(chatId, msg, "");
            lastWarningTelegramTime = now;
        }
        alarmState.telegramAlertSent = true;
    }
}

static void handleWarning(int gasADC, float temp, LiquidCrystal_I2C &lcd, UniversalTelegramBot &bot, String chatId, unsigned long now)
{
    Serial.println("[WARNING] Gas/Nhiệt cấp 1 (Bật quạt)");
    setDevices(true, true, false, true);

    currentAlertLevel = "warning";
    currentAlertMsg = "Gas/Nhiệt cấp 1 - Bật quạt thông gió";
    alarmState.telegramAlertSent = true;

    // Cập nhật trạng thái còi: lúc này không có lửa nguy hiểm (chỉ warning), nên tắt còi
    setBuzzerState(false, alarmState.alarmAcknowledged);

    lcd.setCursor(0, 1);
    lcd.print(">GAS C1: QUAT<  ");

    if (!alarmState.alarmAcknowledged &&
        (lastWarningTelegramTime == 0 ||
         now - lastWarningTelegramTime >= TELEGRAM_WARNING_INTERVAL))
    {
        String msg = "⚠️ [CẢNH BÁO CẤP 1 - TRONG CA NẤU]\n";
        msg += "🔹 MỨC: Gas/Nhiệt cấp 1\n";
        msg += "⛽ Gas: " + String(adcToPPM(gasADC), 1) + " ppm\n";
        msg += "🌡️ Nhiệt: " + String(temp, 1) + "°C\n";
        msg += "💨 Trạng thái: BẬT QUẠT THÔNG GIÓ\n";
        msg += String("🤖 Chế độ: ") + (systemModeSetting == "active" ? "Ca nấu" : (systemModeSetting == "idle" ? "Ngoài ca nấu" : "Tự động")) + "\n";
        msg += "🚨 **GỬI /FIRECLEAR ĐỂ TẮT CẢNH BÁO**\n";
        bot.sendMessage(chatId, msg, "");
        lastWarningTelegramTime = now;
    }
}

static void handleNormal(LiquidCrystal_I2C &lcd, UniversalTelegramBot &bot, String chatId)
{
    Serial.println("[OK] Bình thường");
    setDevices(true, true, false, false);

    currentAlertLevel = "normal";
    currentAlertMsg = "";

    // QUAN TRỌNG: Reset alarmAcknowledged khi hệ thống về bình thường
    // Điều này đảm bảo các sự kiện nguy hiểm MỚI sẽ được báo lại
    // (tránh trường hợp /fireclear đặt = true rồi kẹt mãi)
    alarmState.alarmAcknowledged = false;

    // Cập nhật trạng thái còi: hệ thống bình thường -> còi tắt
    setBuzzerState(false, alarmState.alarmAcknowledged);

    lcd.setCursor(0, 1);
    lcd.print("Status: Normal  ");

    if (alarmState.telegramAlertSent)
    {
        if (!alarmState.flameWasDetected)
        {
            String msg = "✅ [PHỤC HỒI THÀNH CÔNG]\n";
            msg += "🔹 MỨC: Bình thường\n";
            msg += "💡 Hệ thống quay về tự động.\n";
            msg += "📊 Trạng thái hiện tại:\n";
            msg += "   - Mức cảnh báo: Normal\n";
            msg += String("   - Chế độ: ") + (systemModeSetting == "active" ? "Ca nấu" : (systemModeSetting == "idle" ? "Ngoài ca nấu" : "Tự động")) + "\n";
            msg += "   - Gas: -- ppm\n";
            msg += "   - Nhiệt: --°C\n";
            msg += "   - Lửa: Không phát hiện\n";
            bot.sendMessage(chatId, msg, "");
        }
        alarmState.telegramAlertSent = false;
    }
}

// ================================================================
//  DISPATCHER LOGIC CHÍNH
// ================================================================

void Logic(
    int gasADC, float temp, bool flame, bool activeMode,
    LiquidCrystal_I2C &lcd,
    UniversalTelegramBot &bot, String chatId)
{
    unsigned long now = millis();
    currentMode = activeMode ? "active" : "idle";

    bool willBeCritical = flame || gasADC >= (activeMode ? GAS_DANGER : GAS_WARN)
                                  || temp >= (activeMode ? TEMP_DANGER : TEMP_ALARM);

    auto severityOf = [](const String &level) {
        if (level == "emergency") return 3;
        if (level == "danger") return 2;
        if (level == "warning") return 1;
        return 0;
    };

    int newSeverity = 0;
    if (willBeCritical)
        newSeverity = activeMode ? 2 : 3;
    else if (manualOverride)
        newSeverity = (activeMode && (gasADC >= GAS_WARN || temp >= TEMP_ALARM)) ? 1 : 0;
    else if (activeMode && (gasADC >= GAS_WARN || temp >= TEMP_ALARM))
        newSeverity = 1;

    // Mức nguy hiểm tăng lên hoặc xuất hiện lửa mới → phải báo lại
    // dù người dùng đã xác nhận cảnh báo trước đó.
    if (newSeverity > severityOf(currentAlertLevel) ||
        (flame && !alarmState.flameWasDetected))
    {
        alarmState.alarmAcknowledged = false;
        alarmState.telegramAlertSent = false;
    }

    criticalCondition = willBeCritical;
    if (criticalCondition) {
        if (activeMode)
            handleDanger(gasADC, temp, flame, lcd, bot, chatId, now);
        else
            handleEmergency(gasADC, temp, flame, lcd, bot, chatId, now);
    }
    else if (manualOverride)
        handleManualOverrideScenario(gasADC, temp, flame, activeMode, lcd, bot, chatId, now);
    else if (activeMode && (gasADC >= GAS_WARN || temp >= TEMP_ALARM))
        handleWarning(gasADC, temp, lcd, bot, chatId, now);
    else
        handleNormal(lcd, bot, chatId);

    // ============ TELEGRAM RIÊNG CHO SỰ KIỆN PHÁT HIỆN LỬA ============
    // Sử dụng alarmState.flameWasDetected thay vì biến static flameWasDetected
    // Đảm bảo đồng bộ trạng thái giữa main.cpp và logic.cpp
    if (flame && !alarmState.flameWasDetected)
    {
        if (!alarmState.alarmAcknowledged)
        {
            String msg = "🚨 [PHÁT HIỆN LỬA!] 🚨\n";
            msg += "⚠️ MUC CANH BAO: Detecting flame\n";
            msg += "⛽ Gas: " + String(adcToPPM(gasADC), 1) + " ppm\n";
            msg += "🌡️ Nhiệt: " + String(temp, 1) + "°C\n";
            msg += "🔥 LỬA: CÓ\n";
            msg += String("🤖 Chế độ: ") + (activeMode ? "Ca nấu" : "Ngoài ca nấu") + "\n";
            msg += "🔒 Trạng thái: Đang kiểm tra an toàn\n";
            msg += "🚨 **GỬI /FIRECLEAR ĐỂ TẮT CẢNH BÁO** 🚨\n";
            bool sent = bot.sendMessage(chatId, msg, "");
            Serial.println(sent ? "[Telegram] Da gui canh bao PHAT HIEN LUA." : "[Telegram] Gui canh bao lua that bai.");
        }
        // Cập nhật state sau khi xử lý xong
        alarmState.telegramAlertSent = true;
    }
    else if (!flame && alarmState.flameWasDetected)
    {
        if (!alarmState.alarmAcknowledged)
        {
            String msg = "ℹ️ [LỬA ĐÃ HẾT]\n";
            msg += "✅ MUC: Phát hiện lua da het.\n";
            msg += "⛽ Gas: " + String(adcToPPM(gasADC), 1) + " ppm | Nhiet do: " + String(temp, 1) + " C\n";
            msg += "🔥 LỬA: Không phát hiện\n";
            msg += String("🤖 Chế độ: ") + (systemModeSetting == "active" ? "Ca nấu" : (systemModeSetting == "idle" ? "Ngoài ca nấu" : "Tự động")) + "\n";
            msg += "🚨 **GỬI /FIRECLEAR ĐỂ TẮT CẢNH BÁO** 🚨\n";
            bool sent = bot.sendMessage(chatId, msg, "");
            Serial.println(sent ? "[Telegram] Da gui thong bao tin hieu lua da het." : "[Telegram] Gui thongbao phuc hoi that bai.");
        }
    }
    // CẬP NHẬT TRẠNG THÁI - Rất quan trọng để đồng bộ với main.cpp
    alarmState.flameWasDetected = flame;
}