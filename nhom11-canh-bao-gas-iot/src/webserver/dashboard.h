#ifndef DASHBOARD_H
#define DASHBOARD_H

#include "dashboard_css.h"
#include "dashboard_js.h"
#include <Arduino.h>

const char DASHBOARD_HTML_HEAD[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Dashboard Cảnh Báo Gas & Cháy - Nhóm 11</title>
    <style>
)rawliteral";

const char DASHBOARD_HTML_BODY[] PROGMEM = R"rawliteral(
    </style>
</head>
<body>
    <div class="header">
        <h1>🛠️ <span>Cảnh Báo Gas & Cháy</span> — Nhóm 11</h1>
        <div class="status-bar">
            <span><span class="status-dot dot-green" id="dotWifi"></span> WiFi: <span id="wifiStatus">Kết nối</span></span>
            <span><span class="status-dot dot-green" id="dotFb"></span> Firebase: <span id="fbStatus">OK</span></span>
            <span><span class="status-dot dot-green" id="dotStatus"></span> Trạng thái: <span id="alertLevel">Đang khởi động</span></span>
            <span>🕒 <span id="lastUpdate">--:--:--</span></span>
            <span>📡 IP: <span id="espIP">--</span></span>
        </div>
    </div>
    <div class="alert-banner" id="alertBanner"></div>
    <div class="grid">
        <div class="card" id="cardGas">
            <div class="card-title">⛽ Nồng Độ Gas (MQ-2)</div>
            <div class="card-value" id="gasValue">--<span class="card-unit"> ppm</span></div>
            <div class="progress-wrap"><div class="progress-bar" id="gasBar"></div></div>
            <div style="margin-top:6px;font-size:0.75rem;color:var(--text-dim)">Ngưỡng: 1000 ppm (Cấp 1) / 2000 ppm (Cấp 2)</div>
        </div>
        <div class="card">
            <div class="card-title">🌡️ Nhiệt Độ & Độ Ẩm</div>
            <div class="card-value" id="tempValue">--<span class="card-unit"> °C</span></div>
            <div style="margin-top:8px;font-size:0.8rem;"><span style="color:var(--text-dim)">Độ ẩm: </span><span id="humValue" style="font-weight:600">--%</span></div>
        </div>
        <div class="card" id="cardFlame">
            <div class="card-title">🔥 Cảm Biến Lửa</div>
            <div class="flame-status">
                <span class="flame-icon" id="flameIcon">🔥</span>
                <div>
                    <div class="card-value" id="flameText" style="font-size:1.4rem;">--</div>
                    <div style="font-size:0.75rem;color:var(--text-dim)" id="flameDesc">Chờ dữ liệu cảm biến</div>
                </div>
            </div>
        </div>
        <div class="card">
            <div class="card-title">🛠️ Trạng Thái Hệ Thống</div>
            <div class="sys-grid">
                <div class="sys-item"><div class="label">Chế độ</div><div class="value" id="modeValue">--</div></div>
                <div class="sys-item"><div class="label">Điều khiển</div><div class="value" id="controlModeValue">--</div></div>
                <div class="sys-item"><div class="label">Cảnh báo</div><div class="value" id="alertSummary">--</div></div>
                <div class="sys-item"><div class="label">Thời gian chạy</div><div class="value" id="uptimeValue">--</div></div>
            </div>
        </div>
    </div>
    <div class="card control-section">
        <h2>Điều Khiển Thiết Bị Từ Xa</h2>
        <p id="controlStatus" role="status" aria-live="polite">Đang chờ ESP32…</p>
        <div class="control-grid">
            <div class="control-item" id="ctrlValve">
                <div class="control-label"><span class="icon">⛽</span><div><div class="name">Van Gas</div><div class="desc">Relay 1</div></div></div>
                <label class="toggle"><input disabled type="checkbox" id="swValve" onchange="sendControl('valve', this.checked)"><span class="slider"></span></label>
            </div>
            <div class="control-item" id="ctrlPower">
                <div class="control-label"><span class="icon">⚡</span><div><div class="name">Nguồn Điện Tổng</div><div class="desc">Relay 2 - Nguồn công suất</div></div></div>
                <label class="toggle"><input disabled type="checkbox" id="swPower" onchange="sendControl('power', this.checked)"><span class="slider"></span></label>
            </div>
            <div class="control-item" id="ctrlBuzzer">
                <div class="control-label"><span class="icon">🔊</span><div><div class="name">Còi Báo Động</div><div class="desc">Buzzer 1kHz</div></div></div>
                <label class="toggle"><input disabled type="checkbox" id="swBuzzer" onchange="sendControl('buzzer', this.checked)"><span class="slider"></span></label>
            </div>
            <div class="control-item" id="ctrlFan">
                <div class="control-label"><span class="icon">💨</span><div><div class="name">Quạt Thông Gió</div><div class="desc">Quạt hút thông gió phòng bếp</div></div></div>
                <label class="toggle"><input disabled type="checkbox" id="swFan" onchange="sendControl('fan', this.checked)"><span class="slider"></span></label>
            </div>
            <div class="control-item control-ack" id="ctrlAckAlarm" style="grid-column: 1 / -1;">
                <div class="control-label">
                    <span class="icon">✅</span>
                    <div>
                        <div class="name">Xác Nhận Cảnh Báo</div>
                        <div class="desc" id="ackDesc">Dừng nhắc Telegram; còi vẫn hú nếu còn lửa</div>
                    </div>
                </div>
                <button disabled id="ackAlarm" onclick="sendAckAlarm()" class="btn-ack">✅ Xác nhận</button>
            </div>
            <div class="control-item control-normal" id="ctrlNormalState" style="grid-column: 1 / -1;">
                <div class="control-label">
                    <span class="icon">🟢</span>
                    <div>
                        <div class="name">Trở về Trạng thái Bình thường</div>
                        <div class="desc" id="normalStateDesc">Đưa khí gas về mức an toàn &amp; khôi phục thiết bị</div>
                    </div>
                </div>
                <button disabled id="btnNormalState" onclick="sendNormalState()" class="btn-normal">🟢 Trở về Bình thường</button>
            </div>
            <div class="control-item" id="ctrlModeSetting" style="grid-column: 1 / -1;">
                <div class="control-label">
                    <span class="icon">⚙️</span>
                    <div>
                        <div class="name">Chế Độ Vận Hành Hệ Thống</div>
                        <div class="desc">Chọn chế độ kiểm tra</div>
                    </div>
                </div>
                <select disabled id="selModeSetting" onchange="sendModeSetting(this.value)" style="background:#0f172a;color:#f1f5f9;border:1px solid #334155;padding:8px 12px;border-radius:8px;font-weight:600;cursor:pointer;">
                    <option value="auto">🤖 Tự động (Theo giờ NTP)</option>
                    <option value="active">🍳 Ca Nấu (Active Mode)</option>
                    <option value="idle">🌙 Ngoài Ca Nấu (Idle Mode)</option>
                </select>
            </div>
            <div class="control-item" id="ctrlResetOverride" style="grid-column: 1 / -1; background: rgba(59, 130, 246, 0.1); border-color: var(--accent);">
                <div class="control-label">
                    <span class="icon">🔄</span>
                    <div>
                        <div class="name">Khôi Phục Tự Động</div>
                        <div class="desc">Hủy điều khiển thủ công, quay về logic an toàn</div>
                    </div>
                </div>
                <button disabled id="resetOverride" onclick="sendResetOverride()" class="btn-auto">
                    🔄 Khôi phục
                </button>
            </div>
        </div>
    </div>
    <div style="text-align:center;margin-top:20px;font-size:0.75rem;color:var(--text-dim)">Hệ thống Cảnh báo Gas & Cháy Thông minh — Nhóm 11 | ESP32 Dashboard v1.0</div>
    <script>
)rawliteral";

const char DASHBOARD_HTML_FOOT[] PROGMEM = R"rawliteral(
    </script>
</body>
</html>
)rawliteral";

#endif
