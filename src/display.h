#ifndef H_DISPLAY
#define H_DISPLAY

#include <stdint.h>

// TFT 引脚定义（软件 SPI，与卫星程序 & Gemini 识图结果一致）
// TFT 引脚: GND VCC SCL SDA RES DC CS (BLK 未接线)
// ESP32-C3:  G   3.3 8   9   10  20 21
#define DISP_TFT_CS     21
#define DISP_TFT_DC     20
#define DISP_TFT_RST    10
#define DISP_TFT_MOSI   9
#define DISP_TFT_SCLK   8
// BLK 未接线，无需定义

// 显示刷新间隔，单位毫秒
#define DISP_REFRESH_MS  500

#ifdef __cplusplus
extern "C" {
#endif

// 初始化 TFT 显示，绘制静态框架
void display_init();

// 从服务器全局变量读取状态并刷新动态内容
// 内部做节流，不会每次调用都写屏
void display_update();

// 设置 WiFi IP 地址字符串（display_init 之后调用，会触发框架刷新）
void display_set_ip(const char* ip);

#ifdef __cplusplus
}
#endif

#endif
