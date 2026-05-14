/**
 * Arduino 版 ESP32MC
 * 协议版本 26.1.2 / 775
 */

#define ARDUINO_PLATFORM

// 硬编码 WiFi 凭证（如果没配过网，用这个兜底）
// 改这里的热点名和密码，重新烧录即可
#define HARDCODE_WIFI_SSID ""
#define HARDCODE_WIFI_PASS ""

#include <Arduino.h>
#include <WiFi.h>
#include <esp_system.h>
#include "globals.h"
#include "arduino_compat.h"
#include "wifi_config.h"
#include "display.h"

extern "C" void esp32mc_start();

static bool wifi_ready = false;
static bool server_started = false;
static bool wifi_connecting = false;
static unsigned long last_wifi_retry = 0;

static const uint8_t kWebCfgButtonPin = 0;      // IO0 / BOOT 键
static const uint8_t kServerActivityLedPin = 4; // IO4 活动灯（IO7 实际接了 TFT DC）

static const char *resetReasonString(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_UNKNOWN: return "unknown";
    case ESP_RST_POWERON: return "power_on";
    case ESP_RST_EXT: return "external";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "int_wdt";
    case ESP_RST_TASK_WDT: return "task_wdt";
    case ESP_RST_WDT: return "other_wdt";
    case ESP_RST_DEEPSLEEP: return "deepsleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO: return "sdio";
    default: return "unmapped";
  }
}

static void startServerTask() {
  if (server_started) return;

#ifdef ESP32C3_PLATFORM
  // ESP32-C3 是单核 RISC-V，不能指定核心号
  // 栈也适当减小以节省内存
  BaseType_t task_ok = xTaskCreate(
    [](void*) { esp32mc_start(); vTaskDelete(NULL); },
    "esp32mc",
    12288,
    NULL,
    5,
    NULL
  );
#else
  BaseType_t task_ok = xTaskCreatePinnedToCore(
    [](void*) { esp32mc_start(); vTaskDelete(NULL); },
    "esp32mc",
    16384,
    NULL,
    5,
    NULL,
    1
  );
#endif

  if (task_ok == pdPASS) server_started = true;

  Serial.printf(
    "esp32mc task create: %s, free heap after create: %u bytes\n",
    task_ok == pdPASS ? "ok" : "failed",
    ESP.getFreeHeap()
  );
}

void WiFiEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Serial.print("WiFi connected, IP: ");
      Serial.println(WiFi.localIP());
      wifi_ready = true;
      wifi_connecting = false;
      arduino_activity_led_set_enabled(1);
      display_set_ip(WiFi.localIP().toString().c_str());
      startServerTask();
      break;

    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Serial.println("WiFi disconnected");
      wifi_ready = false;
      wifi_connecting = false;
      arduino_activity_led_set_enabled(0);
      // 不在这里重连，交给 loop() 处理
      break;

    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  esp_reset_reason_t reset_reason = esp_reset_reason();
  Serial.println("\nESP32MC starting...");
  Serial.printf("Reset reason: %d (%s)\n", (int)reset_reason, resetReasonString(reset_reason));
  Serial.printf("Free heap on boot: %u bytes\n", ESP.getFreeHeap());

  // 尽早初始化 TFT，避免在 WiFi 事件回调中操作 SPI
  display_init();

  arduino_activity_led_begin(kServerActivityLedPin, LOW);
  arduino_activity_led_set_enabled(0);

  wifiCfgInit(kWebCfgButtonPin, 3000, 180000);

  // 彻底重置 WiFi，避免 NVS 残留导致 "sta is connecting" 冲突
  WiFi.mode(WIFI_OFF);
  delay(500);
  WiFi.persistent(false);   // 不读 NVS 里的旧凭证，防止自动重连
  WiFi.mode(WIFI_STA);
  WiFi.onEvent(WiFiEvent);
  delay(300);
  Serial.printf("WiFi connecting to: %s\n", HARDCODE_WIFI_SSID);
  wifi_connecting = true;
  WiFi.begin(HARDCODE_WIFI_SSID, HARDCODE_WIFI_PASS);
}

void loop() {
  wifiCfgPoll();
  display_update();

  // WiFi 重连逻辑（不在事件回调里做，避免状态冲突）
  if (!wifi_ready && !wifi_connecting) {
    unsigned long now = millis();
    if (now - last_wifi_retry > 10000) {  // 每 10 秒重试一次
      last_wifi_retry = now;
      wifi_connecting = true;
      Serial.printf("Retry WiFi: %s\n", HARDCODE_WIFI_SSID);
      WiFi.begin(HARDCODE_WIFI_SSID, HARDCODE_WIFI_PASS);
    }
  }

  vTaskDelay(pdMS_TO_TICKS(20));
}
