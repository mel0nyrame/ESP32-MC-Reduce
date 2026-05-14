# ESP32MC Server

跑在 **ESP32 / ESP32-C3** 上的极简 Minecraft Java 版服务器。

协议版本 **26.1.2 / 775**（Minecraft Java 1.21 / 1.21.1）。

核心逻辑全部用 C 实现，网络层通过兼容层接到 Arduino `WiFiServer / WiFiClient`。一块几十块钱的单片机就是你的 MC 服务器。

## 特性

- 玩家登录、出生、移动、聊天
- 区块生成、基础地形、生物群系
- 方块放置 / 破坏、简单流体模拟
- 背包、合成、熔炉
- 基础 Mob 刷新和 AI 行为
- TFT 屏幕实时状态显示（玩家数、IP、Tick）
- 串口 / Web 配网
- 可选世界数据落盘（LittleFS）
- 兼容 ESP32（双核 Xtensa）和 ESP32-C3（单核 RISC-V）

这不是完整原版服，目标也不是兼容插件生态。它更像一个能在单片机上自己跑起来的实验性生存服。

## 硬件要求

| 芯片 | Flash | SRAM | 状态 |
|------|-------|------|------|
| ESP32 | 4MB | 520KB | 完全支持 |
| ESP32-C3 | 4MB | 400KB | 支持（默认降配） |

推荐搭配 **0.96 寸 160×80 ST7735 TFT 显示屏**，实时查看服务器状态。

## 快速开始

### 1. 配置 WiFi

打开 `src/code.ino`，修改热点信息：

```cpp
#define HARDCODE_WIFI_SSID "你的热点名"
#define HARDCODE_WIFI_PASS "你的热点密码"
```

> ESP32-C3 仅支持 **2.4GHz WiFi**。iPhone 热点需开启"最大兼容性"，安卓需选择 2.4GHz 频段。

### 2. 编译烧录

用 Arduino IDE 打开 `src/code.ino`：

1. 选择开发板 **ESP32 Dev Module** 或 **ESP32-C3 Dev Module**
2. 安装依赖库：**Adafruit ST7735 and ST7789 Library**、**Adafruit GFX Library**
3. 编译并烧录

### 3. 连接

ESP32 连上 WiFi 后，屏幕会显示 IP 地址。用 Minecraft **1.21.x** 客户端连接 `IP:25565` 即可。

## TFT 屏幕接线

| TFT 引脚 | ESP32 / C3 GPIO |
|----------|-----------------|
| GND | GND |
| VCC | 3.3V |
| SCL | 8 |
| SDA (MOSI) | 9 |
| RES | 10 |
| DC | 20 |
| CS | 21 |
| BLK | 不接 |

屏幕显示内容：服务器标题、WiFi IP、在线玩家数、玩家名列表、Tick 活动指示条。

## 项目结构

| 文件 | 说明 |
|------|------|
| `code/code.ino` | Arduino 入口，WiFi 连接，拉起服务器任务 |
| `code/display.cpp` / `code/display.h` | TFT 状态显示模块 |
| `code/wifi_config.cpp` / `code/wifi_config.h` | 串口 / Web 配网 |
| `main.c` | 主循环、连接管理、收包分发 |
| `packets.c` / `packets.h` | Minecraft 协议收发 |
| `procedures.c` / `procedures.h` | 玩家、方块、Mob、Tick 逻辑 |
| `worldgen.c` / `worldgen.h` | 地形和区块生成 |
| `crafting.c` / `crafting.h` | 合成和熔炉 |
| `serialize.c` / `serialize.h` | 世界数据读写 |
| `arduino_compat.cpp` / `arduino_compat.h` | Arduino 网络兼容层 |
| `globals.h` | 编译开关和配置常量 |

## 配置参数

所有开关都在 `globals.h` 里，关键参数：

```cpp
#define VIEW_DISTANCE 1       // 视距（1~2，越小越省带宽）
#define CHUNK_SIZE 4          // 区块大小（2 的幂，4 或 8）
#define MAX_PLAYERS 6         // 最大玩家数（C3 默认 6，ESP32 默认 16）
#define MAX_BLOCK_CHANGES 8000 // 方块改动记录上限
#define GAMEMODE 0            // 0=生存 1=创造 2=冒险 3=旁观
```

## ESP32-C3 适配说明

ESP32-C3 为单核 RISC-V，内存比标准 ESP32 少约 120KB。项目自动检测芯片型号并调整：

- `MAX_PLAYERS`：16 → 6
- `MAX_BLOCK_CHANGES`：20000 → 8000
- 任务栈：16KB → 12KB
- 任务创建时不再指定核心号

## 常见问题

**WiFi 一直显示 "connecting..."**
- 检查热点是否为 2.4GHz
- 检查 SSID / 密码是否正确
- 打开串口监视器（115200 波特率）看日志

**客户端登录后秒断**
- 调整 `globals.h` 中 `VIEW_DISTANCE=1`、`CHUNK_SIZE=4` 减少单次数据量
- 关闭后台下载等占用 WiFi 带宽的操作

**屏幕不亮**
- 确认 TFT 引脚接线与上表一致
- 确认已安装 Adafruit ST7735 和 GFX 库

## 致谢

本项目代码基于 **[GYGKHD/ESP32-MC](https://github.com/GYGKHD/ESP32-MC)**，感谢原作者的开源贡献。

原始项目又参考了 [p2r3/bareiron](https://github.com/p2r3/bareiron)。
