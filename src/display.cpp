/**
 * ESP32MC 状态显示模块
 * 驱动 0.96 寸 160x80 ST7735 TFT
 * 通过 loop() 在主任务中刷新，读取服务器全局变量
 */

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include "display.h"

// 服务器全局变量（C 链接，无锁读取）
extern "C" {
  #include "globals.h"

  // tools.c 中的变量，不在 globals.h 中声明
  extern uint64_t total_bytes_received;
}

// 颜色定义（赛博朋克风格）
#define CYBER_BG        ST77XX_BLACK
#define CYBER_GREEN     0x07E0
#define CYBER_ACCENT    0x07FF
#define CYBER_LIGHT     0xFD20
#define CYBER_DIM       0x528A

// 软件 SPI 实例
static Adafruit_ST7735 _tft(
  DISP_TFT_CS, DISP_TFT_DC, DISP_TFT_MOSI,
  DISP_TFT_SCLK, DISP_TFT_RST
);

// 状态缓存，避免重复绘制
static char  _ip[20]           = "";
static bool  _ip_changed        = false;
static int   _last_online       = -1;
static char  _last_names[48]    = "";
static int64_t _last_update_us  = 0;
static bool  _initialized       = false;

void display_set_ip(const char* ip) {
  if (ip) {
    strncpy(_ip, ip, sizeof(_ip) - 1);
    _ip[sizeof(_ip) - 1] = 0;
    _ip_changed = true;
  }
}

// 颜色变暗
static uint16_t dim_color(uint16_t color, float factor) {
  uint8_t r = ((color >> 11) & 0x1F);
  uint8_t g = ((color >> 5) & 0x3F);
  uint8_t b = (color & 0x1F);
  r = (uint8_t)(r * factor);
  g = (uint8_t)(g * factor);
  b = (uint8_t)(b * factor);
  return ((uint16_t)r << 11) | ((uint16_t)g << 5) | b;
}

// 绘制静态框架
static void draw_frame() {
  _tft.fillScreen(CYBER_BG);

  // 标题 ESP32MC + 端口
  _tft.setTextColor(CYBER_GREEN);
  _tft.setTextSize(1);
  _tft.setCursor(1, 2);
  _tft.print("ESP32MC");

  _tft.setTextColor(CYBER_ACCENT);
  _tft.setCursor(100, 2);
  _tft.print(":25565");

  // IP 地址
  _tft.setTextColor(CYBER_DIM);
  _tft.setCursor(1, 12);
  _tft.print(_ip[0] ? _ip : "connecting...");

  // 分割线
  _tft.drawFastHLine(0, 22, 160, dim_color(CYBER_GREEN, 0.3f));

  // "PLAYERS" 标签
  _tft.setTextColor(CYBER_LIGHT);
  _tft.setCursor(1, 26);
  _tft.print("PLAYERS");

  // 底部边框线
  _tft.drawFastHLine(0, 71, 160, dim_color(CYBER_GREEN, 0.3f));
}

// 绘制在线玩家数（大字）
static void draw_player_count(int online) {
  _tft.fillRect(1, 38, 80, 20, CYBER_BG);
  _tft.setTextSize(2);
  _tft.setTextColor(CYBER_GREEN);
  _tft.setCursor(1, 38);

  char buf[12];
  snprintf(buf, sizeof(buf), "%d/%d", online, MAX_PLAYERS);
  _tft.print(buf);
}

// 绘制在线玩家名列表
static void draw_player_names(int online) {
  _tft.fillRect(1, 60, 158, 10, CYBER_BG);

  // 收集玩家名
  char names[48] = "";
  int count = 0;
  for (int i = 0; i < player_data_count; i++) {
    if (player_data[i].client_fd == -1) continue;
    if (player_data[i].name[0] == 0) continue;
    if (count > 0) strncat(names, ", ", sizeof(names) - strlen(names) - 1);
    strncat(names, player_data[i].name, sizeof(names) - strlen(names) - 1);
    count++;
    if (strlen(names) > 28) break;
  }

  _tft.setTextSize(1);
  _tft.setCursor(1, 60);
  if (count == 0) {
    _tft.setTextColor(CYBER_DIM);
    _tft.print("-- empty --");
  } else {
    _tft.setTextColor(CYBER_ACCENT);
    _tft.print(names);
  }

  // 缓存名字用于下次比对
  strncpy(_last_names, names, sizeof(_last_names) - 1);
}

// 绘制活动指示条 + tick 计数
static void draw_activity_bar() {
  int bar_x = 1, bar_y = 74, bar_w = 100, bar_h = 5;

  _tft.fillRect(bar_x, bar_y, bar_w, bar_h, CYBER_BG);
  _tft.drawRect(bar_x, bar_y, bar_w, bar_h, CYBER_DIM);

  // 动画填充
  int fill = (int)(server_ticks % 20) * bar_w / 20;
  if (fill > 0) {
    _tft.fillRect(bar_x, bar_y, fill, bar_h, CYBER_GREEN);
  }

  // tick 数字
  _tft.setTextSize(1);
  _tft.setTextColor(CYBER_LIGHT);
  _tft.fillRect(106, 74, 53, 8, CYBER_BG);
  _tft.setCursor(106, 74);

  char tbuf[16];
  snprintf(tbuf, sizeof(tbuf), "T:%lu", (unsigned long)server_ticks);
  _tft.print(tbuf);
}

// === 公开接口 ===

void display_init() {
  _tft.initR(INITR_MINI160x80);
  _tft.setRotation(1);
  _tft.setTextWrap(false);
  draw_frame();
  _last_update_us = esp_timer_get_time();
  _initialized = true;
}

void display_update() {
  if (!_initialized) return;

  // 节流
  int64_t now = esp_timer_get_time();
  if (now - _last_update_us < (int64_t)DISP_REFRESH_MS * 1000LL) return;
  _last_update_us = now;

  // IP 地址更新 → 重绘框架
  if (_ip_changed) {
    _ip_changed = false;
    draw_frame();
    // 框架重绘后强制刷新动态区域
    _last_online = -1;
    _last_names[0] = 0;
  }

  // 统计在线玩家（有名字且已进入玩法阶段）
  int online = 0;
  for (int i = 0; i < player_data_count; i++) {
    if (player_data[i].client_fd != -1 && player_data[i].name[0] != 0) {
      online++;
    }
  }

  // 玩家数变化 → 重绘数字
  if (online != _last_online) {
    _last_online = online;
    draw_player_count(online);
  }

  // 名字列表变化 → 重绘名字
  {
    // 快速构建名字快照做对比
    char cur_names[48] = "";
    for (int i = 0; i < player_data_count; i++) {
      if (player_data[i].client_fd == -1) continue;
      if (player_data[i].name[0] == 0) continue;
      if (cur_names[0]) strncat(cur_names, ",", sizeof(cur_names) - strlen(cur_names) - 1);
      strncat(cur_names, player_data[i].name, sizeof(cur_names) - strlen(cur_names) - 1);
      if (strlen(cur_names) > 28) break;
    }
    if (strcmp(cur_names, _last_names) != 0) {
      draw_player_names(online);
    }
  }

  // 活动条每轮都刷新（带动画）
  draw_activity_bar();
}
