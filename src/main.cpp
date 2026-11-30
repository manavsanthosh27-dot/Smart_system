#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include "secrets.h"

WebServer server(80);

// ==========================================
// PIN CONFIGURATION
// ==========================================

#define LED_PIN     25
#define RELAY_PIN   32
#define SERVO_PIN   33
#define IR_PIN      26

// Relay is active LOW
#define RELAY_ON    LOW
#define RELAY_OFF   HIGH

// IR sensor is ACTIVE HIGH
#define IR_DETECTED HIGH

// Servo positions
#define DOOR_LOCKED     0
#define DOOR_UNLOCKED   90

// ==========================================
// BUZZER
// ==========================================

#define BUZZER_PIN 17
#define BEEP_DURATION_MS 100

bool beepActive = false;
unsigned long beepStartTime = 0;

void beep() {
    digitalWrite(BUZZER_PIN, HIGH);
    beepActive = true;
    beepStartTime = millis();
}

void updateBuzzer() {
    if (beepActive && millis() - beepStartTime >= BEEP_DURATION_MS) {
        digitalWrite(BUZZER_PIN, LOW);
        beepActive = false;
    }
}


//---------------------------
//DHT setup
//---------------------------
#define DHT_PIN 27
#define DHT_TYPE DHT11

DHT dht(DHT_PIN, DHT_TYPE);

float temperature = 0;
float humidity = 0;


// ==========================================
// LCD
// ==========================================

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ==========================================
// SERVO
// ==========================================

Servo doorServo;

bool doorUnlocked = false;

// ==========================================
// IR STATE
// ==========================================

bool previousIRState = LOW;


// Forward declarations
void beep();
void updateBuzzer();
void updateLCD();
void handleReboot();


// ==========================================
// LCD FUNCTIONS
// ==========================================

void showNormalLCD() {

    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print("NEXUS HOME");

    lcd.setCursor(0, 1);
    lcd.print("Loading...");
}

// LCD message state
// 0 = normal
// 1 = welcome
// 2 = no entry
// 3 = goodbye

int lcdMessageState = 0;
unsigned long lcdMessageStart = 0;


void showWelcome() {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("WELCOME TO");
    lcd.setCursor(0, 1);
    lcd.print("NEXUS HOME");

    Serial.println(">>> Person arrived");
    Serial.println(">>> Welcome to NEXUS HOME");

    lcdMessageState = 1;
    lcdMessageStart = millis();
}



void showGoodbye() {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("THANKS FOR");
    lcd.setCursor(0, 1);
    lcd.print("STOPPING BY!");

    Serial.println(">>> Person left");
    Serial.println(">>> Thanks for stopping by!");

    lcdMessageState = 3;
    lcdMessageStart = millis();
}

void updateLCD() {

    unsigned long elapsed = millis() - lcdMessageStart;

    // WELCOME -> NO ENTRY after 4 seconds
    if (lcdMessageState == 1 && elapsed >= 4000) {

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Sup Fellas!");
        lcd.setCursor(0, 1);
        lcd.print("Oops! NO ENTRY");

        Serial.println(">>> Sup Fellas!");
        Serial.println(">>> NO ENTRY");

        lcdMessageState = 2;
        lcdMessageStart = millis();
    }

    // NO ENTRY -> NORMAL after another 4 seconds
    else if (lcdMessageState == 2 && elapsed >= 4000) {
        showNormalLCD();
        lcdMessageState = 0;
    }

    // GOODBYE -> NORMAL after 2 seconds
    else if (lcdMessageState == 3 && elapsed >= 2000) {
        showNormalLCD();
        lcdMessageState = 0;
    }
}

// ==========================================
// IR SENSOR
// ==========================================

void checkIRSensor() {
    bool currentIRState = digitalRead(IR_PIN);

    // Person ARRIVES
    if (currentIRState == LOW &&
        previousIRState == HIGH) {
        showWelcome();
    }

    // Person LEAVES
    if (currentIRState == HIGH &&
        previousIRState == LOW) {
        showGoodbye();
    }

    previousIRState = currentIRState;
}

//DHT function live
void updateDHT() {

    static unsigned long lastDHTRead = 0;

    if (millis() - lastDHTRead < 2000) {
        return;
    }

    lastDHTRead = millis();

    float newTemperature = dht.readTemperature();
    float newHumidity = dht.readHumidity();

    if (!isnan(newTemperature)) {
        temperature = newTemperature;
    }

    if (!isnan(newHumidity)) {
        humidity = newHumidity;
    }
}


void handleSensorData() {

    String json = "{";
    json += "\"temperature\":" + String(temperature, 1) + ",";
    json += "\"humidity\":" + String(humidity, 1);
    json += "}";

    server.send(200, "application/json", json);
} 


// ==========================================
// WEB PAGE
// ==========================================

void handleRoot() {
    String page = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<meta name="theme-color" content="#0d1117">
<title>NEXUS HOME</title>
<style>
:root {
    --bg: #0d1117;
    --card: #161b22;
    --card-hover: #1f2937;
    --border: #30363d;
    --text: #e6edf3;
    --text-muted: #8b949e;
    --accent: #58a6ff;
    --accent-glow: rgba(88,166,255,0.4);
    --success: #3fb950;
    --success-glow: rgba(63,185,80,0.4);
    --danger: #f85149;
    --danger-glow: rgba(248,81,73,0.4);
    --warning: #d29922;
    --radius: 16px;
    --radius-sm: 10px;
    --shadow: 0 8px 32px rgba(0,0,0,0.4);
    --shadow-lg: 0 16px 48px rgba(0,0,0,0.5);
}

* { margin: 0; padding: 0; box-sizing: border-box; }

body {
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Oxygen, Ubuntu, sans-serif;
    background: var(--bg);
    color: var(--text);
    min-height: 100vh;
    padding: env(safe-area-inset-top) 16px 100px;
    line-height: 1.5;
    -webkit-font-smoothing: antialiased;
    -moz-osx-font-smoothing: grayscale;
}

body::before {
    content: '';
    position: fixed;
    inset: 0;
    background: 
        radial-gradient(ellipse 80% 50% at 50% -20%, rgba(88,166,255,0.08) 0%, transparent 70%),
        radial-gradient(ellipse 60% 40% at 100% 100%, rgba(63,185,80,0.06) 0%, transparent 60%);
    pointer-events: none;
    z-index: -1;
}

.header {
    text-align: center;
    padding: 24px 16px 16px;
    animation: fadeSlideDown 0.6s cubic-bezier(0.16,1,0.3,1);
}

.header h1 {
    font-size: clamp(28px, 6vw, 36px);
    font-weight: 700;
    letter-spacing: -0.5px;
    background: linear-gradient(135deg, var(--text) 0%, var(--accent) 100%);
    -webkit-background-clip: text;
    -webkit-text-fill-color: transparent;
    background-clip: text;
}

.header .subtitle {
    color: var(--text-muted);
    font-size: 14px;
    margin-top: 6px;
    font-weight: 400;
}

.grid {
    display: grid;
    grid-template-columns: 1fr;
    gap: 14px;
    max-width: 480px;
    margin: 0 auto;
    padding: 0 4px;
}

.card {
    background: var(--card);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    padding: 20px;
    box-shadow: var(--shadow);
    transition: transform 0.2s ease, box-shadow 0.2s ease, border-color 0.2s ease;
    animation: fadeSlideUp 0.5s cubic-bezier(0.16,1,0.3,1) backwards;
    position: relative;
    overflow: hidden;
}

.card::before {
    content: '';
    position: absolute;
    top: 0; left: 0; right: 0;
    height: 3px;
    background: linear-gradient(90deg, var(--accent), var(--success));
    opacity: 0;
    transition: opacity 0.3s ease;
}

.card:hover, .card:active {
    transform: translateY(-2px);
    box-shadow: var(--shadow-lg);
    border-color: var(--accent);
}

.card:hover::before, .card:active::before { opacity: 1; }

.card:nth-child(1) { animation-delay: 0.05s; }
.card:nth-child(2) { animation-delay: 0.1s; }
.card:nth-child(3) { animation-delay: 0.15s; }
.card:nth-child(4) { animation-delay: 0.2s; }

.card-header {
    display: flex;
    align-items: center;
    gap: 12px;
    margin-bottom: 16px;
}

.icon-wrapper {
    width: 48px;
    height: 48px;
    border-radius: 12px;
    display: flex;
    align-items: center;
    justify-content: center;
    flex-shrink: 0;
    box-shadow: 0 4px 16px rgba(0,0,0,0.3);
}

.icon-wrapper svg { width: 24px; height: 24px; }

.card-title {
    font-size: 17px;
    font-weight: 600;
    letter-spacing: -0.2px;
}

.card-subtitle {
    font-size: 12px;
    color: var(--text-muted);
    font-weight: 400;
}

.light-card .icon-wrapper { background: linear-gradient(135deg, #fbbf24, #f59e0b); }
.light-card .icon-wrapper svg { stroke: #1f1f1f; }

.led-card .icon-wrapper { background: linear-gradient(135deg, #a855f7, #7c3aed); }
.led-card .icon-wrapper svg { stroke: white; }

.door-card .icon-wrapper { background: linear-gradient(135deg, #06b6d4, #0891b2); }
.door-card .icon-wrapper svg { stroke: white; }

.env-card .icon-wrapper { background: linear-gradient(135deg, #f97316, #ea580c); }
.env-card .icon-wrapper svg { stroke: white; }

.system-card .icon-wrapper { background: linear-gradient(135deg, #ef4444, #dc2626); }
.system-card .icon-wrapper svg { stroke: white; }

.btn-warning {
    background: var(--danger);
    color: white;
    box-shadow: 0 4px 16px var(--danger-glow);
}
.btn-warning:active { box-shadow: 0 2px 8px var(--danger-glow); }

.controls {
    display: flex;
    gap: 10px;
    flex-wrap: wrap;
}

.btn {
    flex: 1;
    min-width: 120px;
    padding: 14px 20px;
    font-size: 15px;
    font-weight: 600;
    border: none;
    border-radius: var(--radius-sm);
    cursor: pointer;
    transition: all 0.15s ease;
    touch-action: manipulation;
    -webkit-tap-highlight-color: transparent;
    display: flex;
    align-items: center;
    justify-content: center;
    gap: 8px;
}

.btn:active { transform: scale(0.97); }
.btn:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }

.btn-primary {
    background: var(--accent);
    color: #0d1117;
    box-shadow: 0 4px 16px var(--accent-glow);
}
.btn-primary:active { box-shadow: 0 2px 8px var(--accent-glow); }

.btn-danger {
    background: var(--danger);
    color: white;
    box-shadow: 0 4px 16px var(--danger-glow);
}
.btn-danger:active { box-shadow: 0 2px 8px var(--danger-glow); }

.btn-success {
    background: var(--success);
    color: white;
    box-shadow: 0 4px 16px var(--success-glow);
}
.btn-success:active { box-shadow: 0 2px 8px var(--success-glow); }

.btn-secondary {
    background: var(--border);
    color: var(--text);
    border: 1px solid var(--border);
}
.btn-secondary:active { background: #21262d; }

.btn:disabled {
    opacity: 0.5;
    cursor: not-allowed;
    transform: none;
}

.btn svg { width: 18px; height: 18px; flex-shrink: 0; }

.status-row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 12px 14px;
    background: rgba(255,255,255,0.03);
    border-radius: var(--radius-sm);
    border: 1px solid var(--border);
    margin-bottom: 12px;
}

.status-label {
    font-size: 14px;
    color: var(--text-muted);
    font-weight: 500;
}

.status-badge {
    display: flex;
    align-items: center;
    gap: 8px;
    padding: 6px 12px;
    border-radius: 20px;
    font-size: 13px;
    font-weight: 600;
    text-transform: uppercase;
    letter-spacing: 0.5px;
}

.status-badge.locked {
    background: rgba(248,81,73,0.15);
    color: var(--danger);
    border: 1px solid rgba(248,81,73,0.3);
}
.status-badge.unlocked {
    background: rgba(63,185,80,0.15);
    color: var(--success);
    border: 1px solid rgba(63,185,80,0.3);
}

.status-badge svg { width: 14px; height: 14px; flex-shrink: 0; }

.env-grid {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 10px;
}

.env-item {
    background: rgba(255,255,255,0.03);
    border: 1px solid var(--border);
    border-radius: var(--radius-sm);
    padding: 16px 12px;
    text-align: center;
    transition: border-color 0.2s ease, background 0.2s ease;
}
.env-item:hover { border-color: var(--accent); background: rgba(88,166,255,0.05); }

.env-label {
    font-size: 11px;
    color: var(--text-muted);
    text-transform: uppercase;
    letter-spacing: 0.5px;
    font-weight: 600;
    margin-bottom: 6px;
}

.env-value {
    font-size: 24px;
    font-weight: 700;
    font-variant-numeric: tabular-nums;
    letter-spacing: -0.5px;
    font-family: 'SF Mono', 'Monaco', 'Inconsolata', monospace;
}

.env-value .unit { font-size: 14px; font-weight: 400; color: var(--text-muted); margin-left: 2px; }

.loading-skeleton {
    background: linear-gradient(90deg, var(--border) 25%, #21262d 50%, var(--border) 75%);
    background-size: 200% 100%;
    animation: shimmer 1.5s infinite;
    border-radius: var(--radius-sm);
    height: 36px;
}

@keyframes fadeSlideDown {
    from { opacity: 0; transform: translateY(-20px); }
    to { opacity: 1; transform: translateY(0); }
}

@keyframes fadeSlideUp {
    from { opacity: 0; transform: translateY(20px); }
    to { opacity: 1; transform: translateY(0); }
}

@keyframes shimmer {
    0% { background-position: 200% 0; }
    100% { background-position: -200% 0; }
}

@keyframes pulse {
    0%, 100% { opacity: 1; }
    50% { opacity: 0.6; }
}

@keyframes spin {
    to { transform: rotate(360deg); }
}

.loading { animation: pulse 1.5s ease-in-out infinite; }

.hidden { display: none !important; }

.toast {
    position: fixed;
    bottom: 24px;
    left: 50%;
    transform: translateX(-50%) translateY(100px);
    background: var(--card);
    border: 1px solid var(--border);
    border-radius: var(--radius-sm);
    padding: 12px 20px;
    font-size: 14px;
    font-weight: 500;
    box-shadow: var(--shadow-lg);
    z-index: 1000;
    opacity: 0;
    transition: transform 0.3s cubic-bezier(0.16,1,0.3,1), opacity 0.3s ease;
    display: flex;
    align-items: center;
    gap: 10px;
}
.toast.show { transform: translateX(-50%) translateY(0); opacity: 1; }
.toast.success { border-color: var(--success); }
.toast.error { border-color: var(--danger); }
.toast svg { width: 20px; height: 20px; flex-shrink: 0; }

@media (max-width: 360px) {
    .btn { padding: 12px 14px; font-size: 14px; min-width: 100px; }
    .card { padding: 16px; }
    .env-value { font-size: 20px; }
}

@media (prefers-reduced-motion: reduce) {
    *, *::before, *::after {
        animation-duration: 0.01ms !important;
        transition-duration: 0.01ms !important;
    }
}
</style>
</head>
<body>
<div class="header">
    <h1>NEXUS HOME</h1>
    <div class="subtitle">Smart Home Control Panel</div>
</div>

<div class="grid">
    <!-- SMART FAN -->
    <div class="card light-card">
        <div class="card-header">
            <div class="icon-wrapper">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
                    <path d="M12 2v6M12 16v6M4.93 4.93l4.24 4.24M14.83 14.83l4.24 4.24M2 12h6M16 12h6M4.93 19.07l4.24-4.24M14.83 9.17l4.24-4.24"></path>
                    <circle cx="12" cy="12" r="4"></circle>
                </svg>
            </div>
            <div>
                <div class="card-title">Smart Fan</div>
                <div class="card-subtitle">Main room fan</div>
            </div>
        </div>
        <div class="controls">
            <button class="btn btn-primary" onclick="controlDevice('light', 'on')">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><path d="M12 2v6M12 16v6M4.93 4.93l4.24 4.24M14.83 14.83l4.24 4.24M2 12h6M16 12h6M4.93 19.07l4.24-4.24M14.83 9.17l4.24-4.24"></path><circle cx="12" cy="12" r="4"></circle></svg>
                ON
            </button>
            <button class="btn btn-danger" onclick="controlDevice('light', 'off')">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="10"></circle><line x1="4.93" y1="4.93" x2="19.07" y2="19.07"></line></svg>
                OFF
            </button>
        </div>
    </div>

    <!-- SMART LIGHT -->
    <div class="card led-card">
        <div class="card-header">
            <div class="icon-wrapper">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
                    <polygon points="13 2 3 14 12 14 11 22 21 10 12 10 13 2"></polygon>
                </svg>
            </div>
            <div>
                <div class="card-title">Smart Light</div>
                <div class="card-subtitle">Main room lighting</div>
            </div>
        </div>
        <div class="controls">
            <button class="btn btn-primary" onclick="controlDevice('led', 'on')">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><polygon points="13 2 3 14 12 14 11 22 21 10 12 10 13 2"></polygon></svg>
                ON
            </button>
            <button class="btn btn-danger" onclick="controlDevice('led', 'off')">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="10"></circle><line x1="4.93" y1="4.93" x2="19.07" y2="19.07"></line></svg>
                OFF
            </button>
        </div>
    </div>

    <!-- SMART DOOR -->
    <div class="card door-card">
        <div class="card-header">
            <div class="icon-wrapper">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
                    <path d="M14 20V5a2 2 0 0 0-2-2H6a2 2 0 0 0-2 2v15"></path>
                    <path d="M18 12a2 2 0 0 0 0-4 2 2 0 0 0 0 4z"></path>
                    <path d="M8 16v-3a1 1 0 0 1 1-1h2a1 1 0 0 1 1 1v3"></path>
                </svg>
            </div>
            <div>
                <div class="card-title">Smart Door</div>
                <div class="card-subtitle">Entry control</div>
            </div>
        </div>
        <div class="status-row" id="doorStatus">
            <span class="status-label">Door Status</span>
            <span class="status-badge locked" id="doorBadge">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="11" width="18" height="11" rx="2" ry="2"></rect><path d="M7 11V7a5 5 0 0 1 10 0v4"></path></svg>
                LOCKED
            </span>
        </div>
        <div class="controls">
            <button class="btn btn-success" onclick="controlDevice('door', 'unlock')" id="unlockBtn">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="11" width="18" height="11" rx="2" ry="2"></rect><path d="M7 11V7a5 5 0 0 1 10 0v4"></path></svg>
                UNLOCK
            </button>
            <button class="btn btn-danger" onclick="controlDevice('door', 'lock')" id="lockBtn">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="11" width="18" height="11" rx="2" ry="2"></rect><path d="M7 11V7a5 5 0 0 1 10 0v4"></path></svg>
                LOCK
            </button>
        </div>
    </div>

    <!-- ENVIRONMENT -->
    <div class="card env-card">
        <div class="card-header">
            <div class="icon-wrapper">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
                    <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"></path>
                </svg>
            </div>
            <div>
                <div class="card-title">Environment</div>
                <div class="card-subtitle">Temperature & Humidity</div>
            </div>
        </div>
        <div class="env-grid">
            <div class="env-item">
                <div class="env-label">Temperature</div>
                <div class="env-value" id="temperature">--<span class="unit">°C</span></div>
            </div>
            <div class="env-item">
                <div class="env-label">Humidity</div>
                <div class="env-value" id="humidity">--<span class="unit">%</span></div>
            </div>
        </div>
    </div>
</div>

    <!-- SYSTEM -->
    <div class="card system-card">
        <div class="card-header">
            <div class="icon-wrapper">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
                    <circle cx="12" cy="12" r="3"></circle>
                    <path d="M12 1v4M12 19v4M4.93 4.93l2.83 2.83M16.24 16.24l2.83 2.83M2 12h4M18 12h4M4.93 19.07l2.83-2.83M16.24 7.76l2.83-2.83"></path>
                </svg>
            </div>
            <div>
                <div class="card-title">System</div>
                <div class="card-subtitle">Device management</div>
            </div>
        </div>
        <div class="controls">
            <button class="btn btn-warning" onclick="confirmReboot()">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round">
                    <path d="M23 4v6h-6"></path>
                    <path d="M1 20v-6h6"></path>
                    <path d="M3.51 9a9 9 0 0 1 14.85-3.36L23 10M1 14l4.64 4.36A9 9 0 0 0 20.49 15"></path>
                </svg>
                REBOOT
            </button>
        </div>
    </div>
</div>

<div class="toast" id="toast" role="alert" aria-live="polite">
    <svg id="toastIcon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"></svg>
    <span id="toastMessage"></span>
</div>

<script>
const API_BASE = '';
let doorState = false;

function showToast(message, type = 'success') {
    const toast = document.getElementById('toast');
    const icon = document.getElementById('toastIcon');
    const msg = document.getElementById('toastMessage');
    
    toast.className = 'toast ' + type;
    msg.textContent = message;
    
    if (type === 'success') {
        icon.innerHTML = '<path d="M22 11.08V12a10 10 0 1 1-5.93-9.14"></path><polyline points="22 4 12 14.01 9 11.01"></polyline>';
        icon.style.stroke = '#3fb950';
    } else {
        icon.innerHTML = '<circle cx="12" cy="12" r="10"></circle><line x1="15" y1="9" x2="9" y2="15"></line><line x1="9" y1="9" x2="15" y2="15"></line>';
        icon.style.stroke = '#f85149';
    }
    
    toast.classList.add('show');
    clearTimeout(toast._hideTimer);
    toast._hideTimer = setTimeout(() => toast.classList.remove('show'), 3000);
}

async function controlDevice(device, action) {
    const btn = document.activeElement;
    const originalText = btn.innerHTML;
    btn.disabled = true;
    btn.classList.add('loading');
    btn.innerHTML = '<svg class="spin" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><circle cx="12" cy="12" r="10" stroke-opacity="0.25"></circle><path d="M12 2a10 10 0 0 1 10 10" stroke-linecap="round"></path></svg><span style="width:1.2em"></span>';
    
    try {
        const res = await fetch(`/${device}/${action}`, { method: 'GET' });
        if (res.ok || res.status === 303) {
            if (device === 'door') {
                doorState = (action === 'unlock');
                updateDoorUI();
            }
            showToast(`${device.charAt(0).toUpperCase() + device.slice(1)} turned ${action.toUpperCase()}`, 'success');
        } else {
            throw new Error('Request failed');
        }
    } catch (err) {
        showToast(`Failed to control ${device}`, 'error');
    } finally {
        btn.disabled = false;
        btn.classList.remove('loading');
        btn.innerHTML = originalText;
    }
}

function updateDoorUI() {
    const badge = document.getElementById('doorBadge');
    const unlockBtn = document.getElementById('unlockBtn');
    const lockBtn = document.getElementById('lockBtn');
    
    if (doorState) {
        badge.className = 'status-badge unlocked';
        badge.innerHTML = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="11" width="18" height="11" rx="2" ry="2"></rect><path d="M7 11V7a5 5 0 0 1 10 0v4"></path></svg>UNLOCKED';
        unlockBtn.disabled = true;
        lockBtn.disabled = false;
    } else {
        badge.className = 'status-badge locked';
        badge.innerHTML = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="11" width="18" height="11" rx="2" ry="2"></rect><path d="M7 11V7a5 5 0 0 1 10 0v4"></path></svg>LOCKED';
        unlockBtn.disabled = false;
        lockBtn.disabled = true;
    }
}

async function confirmReboot() {
    if (!confirm('Are you sure you want to reboot the device?')) return;
    
    const btn = event.target.closest('.btn');
    const originalText = btn.innerHTML;
    btn.disabled = true;
    btn.classList.add('loading');
    btn.innerHTML = '<svg class="spin" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><circle cx="12" cy="12" r="10" stroke-opacity="0.25"></circle><path d="M12 2a10 10 0 0 1 10 10" stroke-linecap="round"></path></svg><span style="width:1.2em"></span>';
    
    try {
        const res = await fetch('/reboot', { method: 'GET' });
        if (res.ok) {
            showToast('Rebooting device...', 'success');
        } else {
            throw new Error('Reboot failed');
        }
    } catch (err) {
        showToast('Reboot request failed', 'error');
        btn.disabled = false;
        btn.classList.remove('loading');
        btn.innerHTML = originalText;
    }
}

async function updateSensors() {
    try {
        const res = await fetch('/sensor');
        if (!res.ok) throw new Error('Network response not ok');
        const data = await res.json();
        document.getElementById('temperature').innerHTML = data.temperature.toFixed(1) + '<span class="unit">°C</span>';
        document.getElementById('humidity').innerHTML = data.humidity.toFixed(1) + '<span class="unit">%</span>';
    } catch (err) {
        console.log('Sensor error:', err);
    }
}

function initDoorState() {
    )rawliteral";
    
    if (doorUnlocked) {
        page += "doorState = true;";
    } else {
        page += "doorState = false;";
    }
    
    page += R"rawliteral(
    updateDoorUI();
}
    async function checkDoorStatus() {
    try {
        const res = await fetch('/door/status');

        if (!res.ok) return;

        const status = await res.text();

        if (status === 'UNLOCKED') {
            doorState = true;
        } else {
            doorState = false;
        }

        updateDoorUI();

    } catch (err) {
        // ESP32 may be rebooting
        doorState = false;
        updateDoorUI();
    }
}

initDoorState();
updateSensors();
checkDoorStatus();

setInterval(updateSensors, 2000);
setInterval(checkDoorStatus, 1000);

document.addEventListener('visibilitychange', () => {
    if (!document.hidden) updateSensors();
});

document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
        document.getElementById('toast').classList.remove('show');
    }
});
</script>
</body>
</html>
)rawliteral";

    server.send(200, "text/html", page);
}



// ==========================================
// RELAY
// ==========================================

void relayOn() {
    digitalWrite(RELAY_PIN, RELAY_ON);
    beep();
    server.send(200, "text/plain", "OK");
}


void relayOff() {
    digitalWrite(RELAY_PIN, RELAY_OFF);
    server.send(200, "text/plain", "OK");
}


// ==========================================
// LED
// ==========================================

void ledOn() {
    digitalWrite(LED_PIN, HIGH);
    beep();
    server.send(200, "text/plain", "OK");
}

void ledOff() {
    digitalWrite(LED_PIN, LOW);
    server.send(200, "text/plain", "OK");
}


// ==========================================
// DOOR
// ==========================================

void doorUnlock() {
    doorServo.attach(SERVO_PIN, 500, 2400);

    doorServo.write(DOOR_UNLOCKED);
    delay(500);

    doorServo.detach();

    doorUnlocked = true;

    Serial.println("Door UNLOCKED");

    beep();

    server.send(200, "text/plain", "OK");
}

void doorLock() {
    doorServo.attach(SERVO_PIN, 500, 2400);

    doorServo.write(DOOR_LOCKED);
    delay(500);

    doorServo.detach();

    doorUnlocked = false;

    Serial.println("Door LOCKED");

    beep();

    server.send(200, "text/plain", "OK");
}

void handleDoorStatus() {
    if (doorUnlocked) {
        server.send(200, "text/plain", "UNLOCKED");
    } else {
        server.send(200, "text/plain", "LOCKED");
    }
}

void handleReboot() {

    server.send(200, "text/plain", "Rebooting...");

    delay(100);

    ESP.restart();
}


// ==========================================
// SETUP
// ==========================================

void setup() {

    Serial.begin(115200);

    //DHT 
    dht.begin();
    Serial.println("DHT11 initialized");
    temperature = dht.readTemperature();
    humidity = dht.readHumidity();

    // --------------------------------------
    // GPIO
    // --------------------------------------

    pinMode(LED_PIN, OUTPUT);

    pinMode(RELAY_PIN, OUTPUT);

    pinMode(IR_PIN, INPUT);

    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);

    digitalWrite(LED_PIN, LOW);

    digitalWrite(RELAY_PIN, RELAY_OFF);


    // --------------------------------------
    // LCD
    // --------------------------------------

    Wire.begin(21, 22);

    lcd.init();

    lcd.backlight();

    showNormalLCD();


    // --------------------------------------
    // SERVO
    // --------------------------------------

    doorServo.setPeriodHertz(50);

    doorServo.attach(SERVO_PIN, 500, 2400);
    doorServo.write(DOOR_LOCKED);
    delay(500);
    doorServo.detach();

    doorUnlocked = false;

    Serial.println("Servo initialized");
    Serial.println("Door: LOCKED");


    // --------------------------------------
    // IR
    // --------------------------------------

    previousIRState = digitalRead(IR_PIN);

    Serial.print("Initial IR state: ");
    Serial.println(previousIRState);


    // --------------------------------------
    // Wi-Fi Access Point
    // --------------------------------------

    Serial.println();
    Serial.println("================================");
    Serial.println("       NEXUS HOME");
    Serial.println("================================");

    if (!WiFi.softAP(AP_SSID, AP_PASSWORD)) {

        Serial.println("❌ Failed to start Access Point!");

        while (true) {
            delay(1000);
        }
    }

    Serial.println("✅ Access Point started!");

    Serial.print("Network: ");
    Serial.println(AP_SSID);

    Serial.print("IP address: ");
    Serial.println(WiFi.softAPIP());


    // --------------------------------------
    // WEB ROUTES
    // --------------------------------------

    server.on("/", handleRoot);

    server.on("/light/on", relayOn);
    server.on("/light/off", relayOff);

    server.on("/led/on", ledOn);
    server.on("/led/off", ledOff);

    server.on("/door/unlock", doorUnlock);
    server.on("/door/lock", doorLock);
    server.on("/door/status", handleDoorStatus);

    server.on("/sensor", handleSensorData);
    server.on("/reboot", handleReboot);

    server.begin();

    Serial.println("Web server started!");
}


// ==========================================
// LOOP
// ==========================================

void loop() {

    server.handleClient();

    checkIRSensor();

    updateLCD();

    updateBuzzer();

    updateDHT();
}