#ifndef DASHBOARD_CSS_H
#define DASHBOARD_CSS_H

#include <Arduino.h>

const char DASHBOARD_CSS[] PROGMEM = R"rawliteral(
* { margin: 0; padding: 0; box-sizing: border-box; }

:root {
    --bg: #0f172a;
    --card: #1e293b;
    --card-border: #334155;
    --text: #f1f5f9;
    --text-dim: #94a3b8;
    --accent: #3b82f6;
    --green: #22c55e;
    --red: #ef4444;
    --orange: #f97316;
    --yellow: #eab308;
}

body {
    font-family: 'Segoe UI', system-ui, -apple-system, sans-serif;
    background: var(--bg);
    color: var(--text);
    min-height: 100vh;
    padding: 16px;
}

/* ===== HEADER ===== */
.header {
    text-align: center;
    margin-bottom: 24px;
    padding: 20px;
    background: linear-gradient(135deg, #1e3a5f, #1e293b);
    border-radius: 16px;
    border: 1px solid var(--card-border);
}
.header h1 {
    font-size: 1.5rem;
    font-weight: 700;
    margin-bottom: 8px;
}
.header h1 span { color: var(--accent); }
.status-bar {
    display: flex;
    justify-content: center;
    gap: 20px;
    flex-wrap: wrap;
    font-size: 0.85rem;
    color: var(--text-dim);
}
.status-dot {
    width: 8px; height: 8px;
    border-radius: 50%;
    display: inline-block;
    margin-right: 4px;
    vertical-align: middle;
}
.dot-green { background: var(--green); box-shadow: 0 0 6px var(--green); }
.dot-red { background: var(--red); box-shadow: 0 0 6px var(--red); }
.dot-orange { background: var(--orange); box-shadow: 0 0 6px var(--orange); }
.dot-warning { background: var(--yellow); box-shadow: 0 0 6px var(--yellow); }
.dot-gray { background: #64748b; box-shadow: 0 0 6px #64748b; }

/* ===== ALERT BANNER ===== */
.alert-banner {
    display: none;
    padding: 12px 20px;
    border-radius: 12px;
    margin-bottom: 16px;
    font-weight: 600;
    text-align: center;
    animation: pulse 1.5s infinite;
}
.alert-banner.warning {
    display: block;
    background: rgba(234, 179, 8, 0.15);
    border: 1px solid var(--yellow);
    color: var(--yellow);
}
.alert-banner.danger {
    display: block;
    background: rgba(239, 68, 68, 0.15);
    border: 1px solid var(--red);
    color: var(--red);
}
.alert-banner.acknowledged {
    animation: none;
    opacity: 0.85;
}
@keyframes pulse {
    0%, 100% { opacity: 1; }
    50% { opacity: 0.7; }
}

/* ===== GRID LAYOUT ===== */
.grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(280px, 1fr));
    gap: 16px;
    margin-bottom: 16px;
}

/* ===== CARD CHUNG ===== */
.card {
    background: var(--card);
    border: 1px solid var(--card-border);
    border-radius: 16px;
    padding: 20px;
    transition: transform 0.2s, box-shadow 0.2s;
}
.card:hover {
    transform: translateY(-2px);
    box-shadow: 0 8px 24px rgba(0,0,0,0.3);
}
.card-title {
    font-size: 0.8rem;
    text-transform: uppercase;
    letter-spacing: 1px;
    color: var(--text-dim);
    margin-bottom: 12px;
}
.card-value {
    font-size: 2.2rem;
    font-weight: 700;
    line-height: 1.2;
}
.card-unit {
    font-size: 1rem;
    color: var(--text-dim);
    font-weight: 400;
}

/* ===== PROGRESS BAR ===== */
.progress-wrap {
    margin-top: 12px;
    background: #0f172a;
    border-radius: 8px;
    height: 10px;
    overflow: hidden;
}
.progress-bar {
    height: 100%;
    border-radius: 8px;
    transition: width 0.5s ease, background 0.5s;
    width: 0%;
}

/* ===== FLAME ICON ===== */
.flame-status {
    display: flex;
    align-items: center;
    gap: 12px;
    margin-top: 8px;
}
.flame-icon {
    font-size: 2.5rem;
    transition: all 0.3s;
}
.flame-icon.active {
    animation: flicker 0.3s infinite alternate;
    filter: drop-shadow(0 0 12px var(--red));
}
@keyframes flicker {
    from { transform: scale(1); }
    to { transform: scale(1.15); }
}

/* ===== TOGGLE SWITCH ===== */
.control-section {
    margin-top: 8px;
}
.control-section h2 {
    font-size: 1.1rem;
    margin-bottom: 16px;
    padding-bottom: 8px;
    border-bottom: 1px solid var(--card-border);
}
.control-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(240px, 1fr));
    gap: 12px;
}
.control-item {
    background: var(--card);
    border: 1px solid var(--card-border);
    border-radius: 12px;
    padding: 16px 20px;
    display: flex;
    align-items: center;
    justify-content: space-between;
    transition: border-color 0.3s;
}
.control-item.active {
    border-color: var(--green);
}
.control-label {
    display: flex;
    align-items: center;
    gap: 10px;
}
.control-label .icon {
    font-size: 1.4rem;
}
.control-label .name {
    font-weight: 600;
    font-size: 0.95rem;
}
.control-label .desc {
    font-size: 0.75rem;
    color: var(--text-dim);
}

.toggle {
    position: relative;
    width: 52px;
    height: 28px;
    cursor: pointer;
}
.toggle input {
    opacity: 0;
    width: 0;
    height: 0;
}
.slider {
    position: absolute;
    top: 0; left: 0; right: 0; bottom: 0;
    background: #475569;
    border-radius: 28px;
    transition: 0.3s;
}
.toggle input:disabled + .slider { opacity: .55; cursor: not-allowed; }
.slider::before {
    content: '';
    position: absolute;
    width: 22px; height: 22px;
    left: 3px; bottom: 3px;
    background: white;
    border-radius: 50%;
    transition: 0.3s;
}
.toggle input:checked + .slider {
    background: var(--green);
}
.toggle input:checked + .slider::before {
    transform: translateX(24px);
}

/* ===== NÚT HÀNH ĐỘNG ===== */
.btn-ack, .btn-auto, .btn-normal {
    border: none;
    padding: 10px 18px;
    border-radius: 8px;
    font-weight: 600;
    cursor: pointer;
    color: #fff;
    transition: opacity 0.2s, transform 0.1s;
}
.btn-ack { background: var(--green); }
.btn-auto { background: var(--accent); }
.btn-normal { background: #059669; }
.btn-ack:disabled, .btn-auto:disabled, .btn-normal:disabled {
    opacity: 0.45;
    cursor: not-allowed;
}
.btn-ack:not(:disabled):active, .btn-auto:not(:disabled):active,
.btn-normal:not(:disabled):active {
    transform: scale(0.97);
}
.control-ack {
    background: rgba(34, 197, 94, 0.10);
    border-color: var(--green);
}
.control-ack.locked {
    background: rgba(239, 68, 68, 0.10);
    border-color: var(--red);
}
.control-normal {
    background: rgba(16, 185, 129, 0.10);
    border-color: #10b981;
}
.control-normal.active {
    border-color: var(--green);
    background: rgba(34, 197, 94, 0.15);
}

/* ===== SYSTEM INFO ===== */
.sys-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(140px, 1fr));
    gap: 10px;
    margin-top: 12px;
}
.sys-item {
    background: #0f172a;
    border-radius: 10px;
    padding: 12px;
    text-align: center;
}
.sys-item .label {
    font-size: 0.7rem;
    text-transform: uppercase;
    color: var(--text-dim);
    margin-bottom: 4px;
}
.sys-item .value {
    font-size: 1.1rem;
    font-weight: 600;
}

/* ===== RESPONSIVE ===== */
@media (max-width: 600px) {
    body { padding: 10px; }
    .header h1 { font-size: 1.2rem; }
    .card-value { font-size: 1.8rem; }
    .grid { grid-template-columns: 1fr 1fr; gap: 10px; }
    .control-grid { grid-template-columns: 1fr; }
}
@media (max-width: 380px) {
    .grid { grid-template-columns: 1fr; }
}
)rawliteral";

#endif
