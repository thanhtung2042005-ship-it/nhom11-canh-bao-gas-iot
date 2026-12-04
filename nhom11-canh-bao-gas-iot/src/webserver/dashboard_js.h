#ifndef DASHBOARD_JS_H
#define DASHBOARD_JS_H

#include <Arduino.h>

const char DASHBOARD_JS[] PROGMEM = R"rawliteral(
let fetchErrors = 0;
let lastData = null;
let sending = false;
let pendingId = null;
let controlError = '';

function updateConnectionStatus(d) {
    const dotWifi = document.getElementById('dotWifi');
    const wifiStatus = document.getElementById('wifiStatus');
    if (d.wifi_connected === false) {
        dotWifi.className = 'status-dot dot-red';
        wifiStatus.textContent = 'Mất kết nối';
    } else {
        dotWifi.className = 'status-dot dot-green';
        wifiStatus.textContent = 'Kết nối';
    }

    const dotFb = document.getElementById('dotFb');
    const fbStatus = document.getElementById('fbStatus');
    if (!d.firebase_configured) {
        dotFb.className = 'status-dot dot-gray';
        fbStatus.textContent = 'Chưa cấu hình';
    } else if (d.firebase_ready) {
        dotFb.className = 'status-dot dot-green';
        fbStatus.textContent = 'OK';
    } else {
        dotFb.className = 'status-dot dot-orange';
        fbStatus.textContent = 'Đang kết nối';
    }

    const hostEl = document.getElementById('espIP');
    hostEl.textContent = window.location.host || d.ip || '--';
    hostEl.title = 'ESP32 IP: ' + (d.ip || '--');
}

function renderControls() {
    const ready = lastData && lastData.ready && fetchErrors === 0;
    const busy = sending || pendingId !== null;
    const locked = ready && lastData.control_locked;

    for (const input of document.querySelectorAll('.control-grid input')) {
        input.disabled = !ready || busy || locked;
    }
    document.getElementById('selModeSetting').disabled = !ready || busy;

    const resetBtn = document.getElementById('resetOverride');
    resetBtn.disabled = !ready || busy || !lastData.manual_override;

    const normalBtn = document.getElementById('btnNormalState');
    const gasOverride = !!(lastData && lastData.gas_override);
    normalBtn.disabled = !ready || busy;
    normalBtn.textContent = gasOverride ? '📡 Theo dõi cảm biến lại' : '🟢 Trở về Bình thường';
    document.getElementById('normalStateDesc').textContent = gasOverride
        ? 'Đang giả lập gas bình thường. Nhấn để theo dõi cảm biến thật.'
        : 'Đưa khí gas về mức an toàn & khôi phục thiết bị';
    document.getElementById('ctrlNormalState').className =
        'control-item control-normal' + (gasOverride ? ' active' : '');

    const ackBtn = document.getElementById('ackAlarm');
    const alertActive = ready && !lastData.alarm_acknowledged &&
        (lastData.alert_level === 'warning' ||
         lastData.alert_level === 'danger' ||
         lastData.alert_level === 'emergency');
    ackBtn.disabled = !ready || busy || !alertActive;
    ackBtn.textContent = (lastData && lastData.alarm_acknowledged)
        ? '✅ Đã xác nhận' : '✅ Xác nhận';

    const ackDesc = document.getElementById('ackDesc');
    if (lastData && lastData.alarm_acknowledged) {
        ackDesc.textContent = 'Đã xác nhận. Còi vẫn hú nếu còn lửa.';
    } else {
        ackDesc.textContent = 'Dừng nhắc Telegram; còi vẫn hú nếu còn lửa';
    }

    const status = document.getElementById('controlStatus');
    if (fetchErrors) status.textContent = 'Đang kết nối lại với ESP32…';
    else if (!ready) status.textContent = 'Đang chờ dữ liệu cảm biến…';
    else if (busy) status.textContent = 'Đang chờ ESP32 xử lý lệnh…';
    else if (locked && lastData.alarm_acknowledged) status.textContent =
        '✅ Đã xác nhận. Thiết bị vẫn khóa cho đến khi an toàn.';
    else if (locked) status.textContent =
        '🚨 Nguy hiểm: thiết bị bị khóa. Nhấn "Xác nhận cảnh báo" để dừng nhắc Telegram.';
    else if (controlError) status.textContent = controlError;
    else if (lastData.manual_override) status.textContent = 'Đang điều khiển thủ công.';
    else status.textContent = 'Đang điều khiển tự động.';

    document.getElementById('ctrlAckAlarm').className =
        'control-item control-ack' + (locked ? ' locked' : '');
}

function fetchData() {
    return fetch('/api/data', {cache: 'no-store'})
        .then(r => r.json())
        .then(d => {
            if (!d.ready || (lastData && d.uptime < lastData.uptime)) pendingId = null;
            if (pendingId !== null && d.last_command >= pendingId) pendingId = null;
            lastData = d;
            fetchErrors = 0;
            renderControls();
            updateConnectionStatus(d);
            if (d.ready === false) {
                document.getElementById('wifiStatus').textContent =
                    'Đã kết nối · Chờ dữ liệu cảm biến';
                return;
            }
            updateUI(d);
        })
        .catch(e => {
            fetchErrors++;
            renderControls();
            if (fetchErrors > 3) {
                document.getElementById('dotWifi').className = 'status-dot dot-red';
                document.getElementById('wifiStatus').textContent = 'Mất kết nối';
            }
        });
}

function updateUI(d) {
    const gas = Number(d.gas) || 0;
    const temp = Number(d.temp) || 0;
    const hum = Number(d.humidity) || 0;
    const flame = !!d.flame;

    document.getElementById('gasValue').innerHTML = gas + (d.gas_override
        ? '<span class="card-unit"> ppm (đã reset)</span>'
        : '<span class="card-unit"> ppm</span>');
    document.getElementById('tempValue').innerHTML = temp.toFixed(1) + '<span class="card-unit"> °C</span>';
    document.getElementById('humValue').textContent = hum.toFixed(1) + '%';

    // Thang đo 0–2000: 1000 ppm = 50%, 2000 ppm = 100%
    const gasPercent = Math.min((gas / 2000) * 100, 100);
    const gasBar = document.getElementById('gasBar');
    gasBar.style.width = gasPercent + '%';
    if (gas >= 2000) gasBar.style.background = 'var(--red)';
    else if (gas >= 1000) gasBar.style.background = 'var(--orange)';
    else gasBar.style.background = 'var(--green)';

    const cardGas = document.getElementById('cardGas');
    if (gas >= 2000) cardGas.style.borderColor = 'var(--red)';
    else if (gas >= 1000) cardGas.style.borderColor = 'var(--orange)';
    else cardGas.style.borderColor = 'var(--card-border)';

    const tempEl = document.getElementById('tempValue');
    if (temp >= 60) tempEl.style.color = 'var(--red)';
    else if (temp >= 45) tempEl.style.color = 'var(--orange)';
    else tempEl.style.color = 'var(--text)';

    const flameIcon = document.getElementById('flameIcon');
    const flameText = document.getElementById('flameText');
    const flameDesc = document.getElementById('flameDesc');
    const cardFlame = document.getElementById('cardFlame');
    if (flame) {
        flameIcon.className = 'flame-icon active';
        flameText.textContent = 'PHÁT HIỆN LỬA!';
        flameText.style.color = 'var(--red)';
        flameDesc.textContent = 'CẢNH BÁO: Phát hiện ngọn lửa!';
        flameDesc.style.color = 'var(--red)';
        cardFlame.style.borderColor = 'var(--red)';
    } else {
        flameIcon.className = 'flame-icon';
        flameText.textContent = 'Không phát hiện';
        flameText.style.color = 'var(--green)';
        flameDesc.textContent = 'Cảm biến hồng ngoại bình thường';
        flameDesc.style.color = 'var(--text-dim)';
        cardFlame.style.borderColor = 'var(--card-border)';
    }

    if (!sending && pendingId === null) {
        document.getElementById('swValve').checked = !!d.valve;
        document.getElementById('swPower').checked = !!d.power;
        document.getElementById('swBuzzer').checked = !!d.buzzer;
        document.getElementById('swFan').checked = !!d.fan;
        document.getElementById('selModeSetting').value = d.mode_setting || 'auto';
    }

    document.getElementById('ctrlValve').className = 'control-item' + (d.valve ? ' active' : '');
    document.getElementById('ctrlPower').className = 'control-item' + (d.power ? ' active' : '');
    document.getElementById('ctrlBuzzer').className = 'control-item' + (d.buzzer ? ' active' : '');
    document.getElementById('ctrlFan').className = 'control-item' + (d.fan ? ' active' : '');

    const up = d.uptime || 0;
    const h = Math.floor(up / 3600);
    const m = Math.floor((up % 3600) / 60);
    const s = up % 60;
    document.getElementById('uptimeValue').textContent =
        (h > 0 ? h + 'h ' : '') + m + 'm ' + s + 's';

    const alertEl = document.getElementById('alertLevel');
    const al = d.alert_level || 'normal';
    const banner = document.getElementById('alertBanner');
    const acked = !!d.alarm_acknowledged;
    if (al === 'danger' || al === 'emergency') {
        alertEl.textContent = 'NGUY HIỂM';
        alertEl.style.color = 'var(--red)';
        banner.className = 'alert-banner danger' + (acked ? ' acknowledged' : '');
        banner.textContent = acked
            ? '✅ Đã xác nhận cảnh báo - hệ thống vẫn đang bảo vệ'
            : '🚨 CẢNH BÁO KHẨN CẤP - ' + (d.alert_msg || 'PHÁT HIỆN SỰ CỐ!');
        banner.style.display = 'block';
        document.getElementById('dotStatus').className = 'status-dot dot-red';
    } else if (al === 'warning') {
        alertEl.textContent = 'Cảnh báo';
        alertEl.style.color = 'var(--orange)';
        banner.className = 'alert-banner warning' + (acked ? ' acknowledged' : '');
        banner.textContent = acked
            ? '✅ Đã xác nhận cảnh báo cấp 1 - hệ thống tiếp tục theo dõi'
            : '⚠️ Báo động Cấp 1 - Hệ thống đang xử lý';
        banner.style.display = 'block';
        document.getElementById('dotStatus').className = 'status-dot dot-warning';
    } else {
        alertEl.textContent = 'Bình thường';
        alertEl.style.color = 'var(--green)';
        banner.style.display = 'none';
        document.getElementById('dotStatus').className = 'status-dot dot-green';
    }

    document.getElementById('alertSummary').textContent = alertEl.textContent;

    const modeEl = document.getElementById('modeValue');
    if (d.mode === 'active') {
        modeEl.textContent = 'Đang Nấu';
        modeEl.style.color = 'var(--green)';
    } else {
        modeEl.textContent = 'Nghỉ/Đêm';
        modeEl.style.color = 'var(--text-dim)';
    }

    const controlModeEl = document.getElementById('controlModeValue');
    if (d.manual_override) {
        controlModeEl.textContent = 'Thủ công';
        controlModeEl.style.color = 'var(--orange)';
    } else if (d.mode_setting === 'auto') {
        controlModeEl.textContent = 'Tự động';
        controlModeEl.style.color = 'var(--green)';
    } else {
        controlModeEl.textContent = d.mode_setting === 'active' ? 'Ca nấu' : 'Ngoài ca';
        controlModeEl.style.color = 'var(--accent)';
    }

    const now = new Date();
    document.getElementById('lastUpdate').textContent =
        now.getHours().toString().padStart(2,'0') + ':' +
        now.getMinutes().toString().padStart(2,'0') + ':' +
        now.getSeconds().toString().padStart(2,'0');
}

async function submitControl(payload) {
    if (sending || pendingId !== null) return;
    sending = true;
    controlError = '';
    renderControls();
    try {
        const response = await fetch('/api/control', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify(payload)
        });
        const result = await response.json();
        if (!response.ok || !result.ok) throw new Error(result.error || 'ESP32 từ chối lệnh.');
        pendingId = result.id;
    } catch (error) {
        controlError = 'Lỗi điều khiển: ' + error.message;
        if (lastData && lastData.ready) {
            sending = false;
            updateUI(lastData);
        }
    } finally {
        sending = false;
        renderControls();
    }
}

function sendControl(device, state) { return submitControl({device, state}); }
function sendModeSetting(mode) { return submitControl({device: 'mode_setting', mode}); }
function sendResetOverride() { return submitControl({device: 'reset_override'}); }
function sendAckAlarm() { return submitControl({device: 'ack_alarm'}); }
function sendNormalState() { return submitControl({device: 'reset_to_normal'}); }

async function pollData() {
    await fetchData();
    setTimeout(pollData, 1500);
}
pollData();
)rawliteral";

#endif
