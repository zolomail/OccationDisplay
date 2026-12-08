#include <Arduino.h>
#include <Wire.h>
#include <ctime>
#include <memory>

#include <WiFi.h>
#include <LittleFS.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

// Custom Scene, Service & Effect Headers
#include "Scene.h"
#include "Scenes.h"
#include "Occasions.h"
#include "Calendar.h"
#include "Weather.h"
#include "WebUi.h"
#include "effects/FlyingText.h"

namespace {
// =========================================================================
// Hardware & Timing Configuration (ESP32-S3 SuperMini)
// =========================================================================
namespace Config
{
    constexpr uint8_t  LED_PIN        = 48;

    constexpr uint16_t PANEL_RES_X   = 64;
    constexpr uint16_t PANEL_RES_Y   = 32;
    constexpr uint16_t PANEL_CHAIN   = 3; // 2 chained panels = 128x32

    constexpr int8_t   PIN_R1        = 44; // Routed to RX (GPIO 44)
    constexpr int8_t   PIN_G1        = 13;
    constexpr int8_t   PIN_B1        = 1;
    constexpr int8_t   PIN_R2        = 2;
    constexpr int8_t   PIN_G2        = 12;
    constexpr int8_t   PIN_B2        = 3;

    constexpr int8_t   PIN_A         = 4;
    constexpr int8_t   PIN_B         = 11;
    constexpr int8_t   PIN_C         = 5;
    constexpr int8_t   PIN_D         = 10;
    constexpr int8_t   PIN_E         = -1; // GND (1/16 scan)

    constexpr int8_t   PIN_CLK       = 6;
    constexpr int8_t   PIN_LAT       = 9;
    constexpr int8_t   PIN_OE        = 7;

    constexpr uint8_t  BRIGHTNESS      = 32;
    constexpr uint32_t FRAME_TIME_MS   = 40; // ~25 FPS
    constexpr uint32_t FRAME_BUDGET_US = FRAME_TIME_MS * 1000UL;
    constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000; // Fallback to SetupAp after 15s

    // POSIX timezone string for Central European Time with automatic DST
    constexpr char     TZ_INFO[]     = "CET-1CEST,M3.5.0,M10.5.0/3";
    constexpr char     NTP_SERVER[]  = "pool.ntp.org";
}

// =========================================================================
// Application State
// =========================================================================
std::unique_ptr<MatrixPanel_I2S_DMA> dma_display;
tm current_time{};

std::unique_ptr<FlyingText> ip_overlay;
IPAddress                   cached_ip;

void renderScene(SceneId id, const std::vector<std::pair<String, String>>* scoped_params = nullptr)
{
    Scenes::render(id, *dma_display, current_time, scoped_params);
}

void updateWifiBackground()
{
    if (!WebUi::hasWifiCredentials()) {
        WebUi::resetShowIp();
        return;
    }

    static uint32_t connect_start_ms    = 0;
    static uint32_t retry_wait_start_ms = 0;
    const wl_status_t st = WiFi.status();

    if (st == WL_CONNECTED) {
        connect_start_ms    = 0;
        retry_wait_start_ms = 0;
        WebUi::setWifiStatus("");
        return;
    }

    const char* err_msg = nullptr;
    switch (st) {
        case WL_NO_SSID_AVAIL:   err_msg = "Couldn't find SSID"; break;
        case WL_CONNECT_FAILED:  err_msg = "Bad password!";      break;
        case WL_CONNECTION_LOST: err_msg = "Connection lost!";   break;
        case WL_DISCONNECTED:
        case WL_IDLE_STATUS:
            if (retry_wait_start_ms == 0) {
                if (connect_start_ms == 0) {
                    connect_start_ms = millis();
                } else if (millis() - connect_start_ms >= Config::WIFI_CONNECT_TIMEOUT_MS) {
                    err_msg = "Wi-Fi timeout";
                } else {
                    WebUi::setWifiStatus("Connecting...");
                    return;
                }
            }
            break;
        default:
            err_msg = "Wi-Fi error";
            break;
    }

    if (retry_wait_start_ms == 0) {
        if (err_msg) {
            WebUi::setWifiStatus(err_msg);
            WebUi::resetShowIp();
        }
        connect_start_ms    = 0;
        retry_wait_start_ms = millis();
    } else if (millis() - retry_wait_start_ms >= 30000UL) {
        retry_wait_start_ms = 0;
        connect_start_ms    = millis();
        WebUi::reconnectStation();
    }
}

} // namespace

// =========================================================================
// Setup
// =========================================================================
void setup()
{
    Serial.begin(115200);
    delay(1000);
    pinMode(Config::LED_PIN, OUTPUT);
    pinMode(Config::PIN_R1, OUTPUT);

    // Initialize time structure
    const time_t initial_epoch = 0;
    localtime_r(&initial_epoch, &current_time);

    // Configure HUB75 DMA Display
    HUB75_I2S_CFG mxconfig(
        Config::PANEL_RES_X,
        Config::PANEL_RES_Y,
        WebUi::panelChain()
    );

    mxconfig.gpio.r1  = Config::PIN_R1;
    mxconfig.gpio.g1  = Config::PIN_G1;
    mxconfig.gpio.b1  = Config::PIN_B1;
    mxconfig.gpio.r2  = Config::PIN_R2;
    mxconfig.gpio.g2  = Config::PIN_G2;
    mxconfig.gpio.b2  = Config::PIN_B2;
    mxconfig.gpio.a   = Config::PIN_A;
    mxconfig.gpio.b   = Config::PIN_B;
    mxconfig.gpio.c   = Config::PIN_C;
    mxconfig.gpio.d   = Config::PIN_D;
    mxconfig.gpio.e   = Config::PIN_E;
    mxconfig.gpio.lat = Config::PIN_LAT;
    mxconfig.gpio.oe  = Config::PIN_OE;
    mxconfig.gpio.clk = Config::PIN_CLK;

    mxconfig.double_buff      = true;
    mxconfig.min_refresh_rate = 120;
    mxconfig.clkphase         = false;
    mxconfig.latch_blanking   = 2;
//    mxconfig.i2sspeed         = HUB75_I2S_CFG::HZ_10M;

    dma_display.reset(new MatrixPanel_I2S_DMA(mxconfig));
    dma_display->begin();
    dma_display->setRotation(WebUi::upsideDown() ? 2 : 0);
    dma_display->setBrightness8(WebUi::brightness());
    dma_display->fillScreen(Colors::BLACK);

    if (psramFound()) {
        Serial.printf("PSRAM size: %lu\n", ESP.getPsramSize());
    } else {
        Serial.println("PSRAM not detected!");
    }

    // Initialize LittleFS filesystem
    if (!LittleFS.begin(true)) {
        Serial.println("LittleFS mount failed!");
    } else {
        Serial.println("LittleFS mounted successfully.");
    }

    // Load persisted occasion schedule (or create defaults)
    Occasions::begin();
    Calendar::begin();

    // Configure native ESP32 SNTP with automatic CET/CEST Daylight Saving Time
    configTzTime(Config::TZ_INFO, Config::NTP_SERVER);

    // Start background weather polling task on Core 0
    Weather::begin();

    // Load NVS settings, connect Wi-Fi, and start the HTTP server
    WebUi::begin();

    Serial.println("Start...");
}

void updateCpuNeoPixel(uint32_t frame_us, bool enabled)
{
    static float smoothed_load = 0.0f;
    static uint8_t last_r = 0;
    static uint8_t last_g = 0;
    static uint8_t last_b = 0;

    const float current_load = static_cast<float>(frame_us) / static_cast<float>(Config::FRAME_BUDGET_US);
    smoothed_load = (smoothed_load * 0.70f) + (current_load * 0.30f);

    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    if (enabled) {
        // Map 0%..100% CPU load: Black -> Red -> Orange -> Yellow -> White (WS2812 GRB)
        const float t = constrain(smoothed_load, 0.0f, 1.0f);
        if (t <= 0.25f) {
            r = static_cast<uint8_t>(lroundf((t * 4.0f) * 32.0f));
        } else if (t <= 0.75f) {
            r = 32;
            g = static_cast<uint8_t>(lroundf(((t - 0.25f) * 2.0f) * 32.0f));
        } else {
            r = 32;
            g = 32;
            b = static_cast<uint8_t>(lroundf(((t - 0.75f) * 4.0f) * 32.0f));
        }
    }

    if (r != last_r || g != last_g || b != last_b) {
        last_r = r;
        last_g = g;
        last_b = b;
        rgbLedWrite(Config::LED_PIN, g, r, b);
    }
}

void drawCpuLoadBar(uint32_t render_us)
{
    if (!dma_display) return;

    const int16_t x        = dma_display->width() - 1;
    const int16_t screen_h = dma_display->height();

    // Smooth instantaneous load (EMA) to prevent single-frame flicker
    static float smoothed_load = 0.0f;
    const float current_load   = static_cast<float>(render_us) / static_cast<float>(Config::FRAME_BUDGET_US);
    smoothed_load              = (smoothed_load * 0.70f) + (current_load * 0.30f);

    int16_t bar_h = static_cast<int16_t>(lroundf(smoothed_load * screen_h));
    bar_h         = constrain(bar_h, static_cast<int16_t>(0), screen_h);

    // Peak-hold dot with 60ms decay
    static int16_t  peak_dot        = 0;
    static uint32_t last_peak_decay = 0;
    if (bar_h >= peak_dot) {
        peak_dot = bar_h;
    } else if (millis() - last_peak_decay >= 60) {
        last_peak_decay = millis();
        if (peak_dot > 0) peak_dot--;
    }

    // 1. Clear empty top portion
    if (bar_h < screen_h) {
        dma_display->drawFastVLine(x, 0, screen_h - bar_h, Colors::BLACK);
    }

    // 2. Draw Green (<50%), Yellow (50-80%), Red (>80%) segments bottom-up
    const int16_t yellow_start = screen_h / 2;          // 16
    const int16_t red_start    = (screen_h * 8) / 10;   // 25

    const int16_t green_h = min(bar_h, yellow_start);
    if (green_h > 0) {
        dma_display->drawFastVLine(x, screen_h - green_h, green_h, Colors::GREEN);
    }
    if (bar_h > yellow_start) {
        const int16_t yellow_h = min(bar_h, red_start) - yellow_start;
        if (yellow_h > 0) {
            dma_display->drawFastVLine(x, screen_h - yellow_start - yellow_h, yellow_h, Colors::YELLOW);
        }
    }
    if (bar_h > red_start) {
        const int16_t red_h = bar_h - red_start;
        dma_display->drawFastVLine(x, screen_h - bar_h, red_h, Colors::RED);
    }

    // 3. Peak-hold dot
    if (peak_dot > 0 && peak_dot <= screen_h) {
        dma_display->drawPixel(x, screen_h - peak_dot, (peak_dot > red_start) ? Colors::RED : Colors::WHITE);
    }
}

void drawMemBar()
{
    if (!dma_display) return;

    const int16_t x        = dma_display->width() - 2;
    const int16_t screen_h = dma_display->height();

    const uint32_t total_heap = ESP.getHeapSize();
    const uint32_t free_heap  = ESP.getFreeHeap();
    const uint32_t used_heap  = (total_heap > free_heap) ? (total_heap - free_heap) : 0;
    const float    mem_ratio  = (total_heap > 0)
        ? (static_cast<float>(used_heap) / static_cast<float>(total_heap))
        : 0.0f;

    int16_t bar_h = static_cast<int16_t>(lroundf(mem_ratio * screen_h));
    bar_h         = constrain(bar_h, static_cast<int16_t>(0), screen_h);

    if (bar_h < screen_h) {
        dma_display->drawFastVLine(x, 0, screen_h - bar_h, Colors::BLACK);
    }
    if (bar_h > 0) {
        dma_display->drawFastVLine(x, screen_h - bar_h, bar_h, Colors::BLUE);
    }
}

// =========================================================================
// Main Loop (~25 FPS)
// =========================================================================
void loop()
{
    const uint32_t frame_start_us = micros();

    updateWifiBackground();

    static bool     ever_connected = false;
    static uint32_t wifi_lost_ms   = 0;
    const bool      wifi_connected = (WiFi.status() == WL_CONNECTED);
    if (wifi_connected) {
        ever_connected = true;
        wifi_lost_ms   = 0;
    } else if (ever_connected && wifi_lost_ms == 0) {
        wifi_lost_ms = millis();
    }

    const bool initial_ap_qr = !wifi_connected && !WebUi::hasClientRequested() && (millis() - WebUi::apUpMs() < 30000UL);
    const bool lost_wifi_qr  = ever_connected && !wifi_connected && (wifi_lost_ms != 0) && (millis() - wifi_lost_ms >= 60000UL);

    static uint8_t clear_rot_frames = 0;
    static bool    prev_upside_down = WebUi::upsideDown();
    const bool     cur_upside_down  = WebUi::upsideDown();
    if (cur_upside_down != prev_upside_down) {
        prev_upside_down = cur_upside_down;
        dma_display->setRotation(cur_upside_down ? 2 : 0);
        clear_rot_frames = 2;
    }
    if (clear_rot_frames > 0) {
        dma_display->fillScreen(Colors::BLACK);
        --clear_rot_frames;
    }

    if (!WebUi::isApReady()) {
        renderScene(SceneId::Welcome);
    } else if (initial_ap_qr || lost_wifi_qr) {
        renderScene(SceneId::SetupAp);
    } else {
        const time_t now = time(nullptr);
        localtime_r(&now, &current_time);
        const bool    has_valid_time = (current_time.tm_year >= 120);
        const SceneId override_id    = WebUi::selectedScene();
        if (override_id != SceneId::None) {
            renderScene(override_id);
        } else if (has_valid_time) {
            std::vector<std::pair<String, String>> occ_params;
            const SceneId auto_id = Occasions::resolveActive(current_time, occ_params);
            renderScene(auto_id, &occ_params);
        } else {
            renderScene(SceneId::NormalDays);
        }

        if (WebUi::showIp()) {
            const IPAddress ip = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP() : WiFi.softAPIP();
            if (!ip_overlay || ip != cached_ip) {
                cached_ip  = ip;
                ip_overlay = std::unique_ptr<FlyingText>(
                    new FlyingText(*dma_display, ip.toString(), XPOS_CENTER, 0, 0, 0, Colors::GREEN, ZOLO_MICRO_FONT));
            }
            ip_overlay->render();
        }
    }

    static uint8_t clear_cpu_frames = 0;
    static bool    prev_show_cpu    = true;
    const bool     show_cpu         = WebUi::showCpuLoad();
    if (prev_show_cpu && !show_cpu) {
        clear_cpu_frames = 2;
    }
    prev_show_cpu = show_cpu;

    if (show_cpu) {
        drawMemBar();
        drawCpuLoadBar(micros() - frame_start_us);
    } else if (clear_cpu_frames > 0) {
        dma_display->drawFastVLine(dma_display->width() - 2, 0, dma_display->height(), Colors::BLACK);
        dma_display->drawFastVLine(dma_display->width() - 1, 0, dma_display->height(), Colors::BLACK);
        --clear_cpu_frames;
    }

    static uint8_t prev_brightness = WebUi::brightness();
    const uint8_t  cur_brightness  = WebUi::brightness();
    if (cur_brightness != prev_brightness) {
        prev_brightness = cur_brightness;
        dma_display->setBrightness8(cur_brightness);
    }

    FastHub75::applyPanelCalibration(
        *dma_display,
        WebUi::panelCalibrations(),
        static_cast<size_t>(dma_display->width() / Config::PANEL_RES_X),
        Config::PANEL_RES_X
    );

    dma_display->flipDMABuffer();
    WebUi::handleClient();

    const uint32_t frame_us = micros() - frame_start_us;
    updateCpuNeoPixel(frame_us, WebUi::cpuLed());
    if (frame_us < Config::FRAME_BUDGET_US) {
        const uint32_t remaining_ms = (Config::FRAME_BUDGET_US - frame_us) / 1000UL;
        if (remaining_ms > 0) {
            delay(remaining_ms);
        }
    }
}
