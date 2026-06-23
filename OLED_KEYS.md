# OLED 与按键说明（与 `main.c` / `board.h` 一致）

本文说明 **哪些按键会改 OLED**、**主界面何时刷新**。本工程 **已取消「冻结主界面」功能**（不检测 PB14）。

---

## 1. 引脚与宏（`Library/board.h`）

默认 **`BOARD_4KEY_PAD=0`**：四键共 GND，**K1→PB0、K2→PB1、K3→PB12、K4→PB13**。

| 引脚 | 宏名 | 按下电平 | 作用（与 OLED 的关系） |
|------|------|----------|-------------------------|
| **PB0** | `KEY_ADD_DOWN` | 低 | **当前项报警阈值 +1**。须先用 PB12 选中项。 |
| **PB1** | `KEY_SUB_DOWN` | 低 | **当前项报警阈值 −1**。 |
| **PB12** | `KEY_MODE_DOWN` | 低 | **在三项报警上限之间切换**（M1/M2/M3）。 |
| **PB13** | `KEY_INFO_DOWN` | 低 | **信息页**：中文说明约 **1.5 s** 后回到主界面。 |


若 **`#define BOARD_4KEY_PAD 1`**：**+1** 改到 **PA7**，**−1** 在 **PB0**；**PB14 不在固件中作按键**（`PAD=1` 时亦不初始化 PB14 为输入，避免悬空）。

---

## 2. 主循环里 OLED 的时序（`main.c`）

与报警蜂鸣器的先后关系以源码为准，**不是**「读完传感器立刻蜂鸣」：

1. **`poll_keys_ack_beep()`** → **MQ2/MQ5 采样** 与部分 **`str_*`** → **`Yuzhi_kind_change()`**（阈值变化时可 **`main_oled_paint_all_sensor_value_regions` + `OLED_RefreshPages(0,5)`**）→ **DS18B20** 与 **`str_temp`** 更新 → **`ui_main_oled_line3_quick`**。  
2. **`result[]` / `str`** → **`main_alarm_update_latches()`** → **蜂鸣器 / PA8 / PA12 继电器**（锁存 + 滞回；**在 WiFi 之前**，避免 STA 重连长时间占满串口时整轮不响）。  
3. **WiFi**：**`WIFI_CLOUD_STA=1`** 时 **`wifi_cloud_periodic`**（巴法 TCP）；**`=0`** 时 **`wifi_http_poll`**（本地网页）。  
4. 首次主界面 **`ui_main_oled_sync_invalidate`** 后，**仅当温度/MQ 数值与缓存不一致**时 **`main_oled_sensor_values_to_gram_if_changed`** 再 **`OLED_RefreshPages`** 对应页（0–1 / 2–3 / 4–5）；第 4 行尾在 WiFi 或 **M1/M2/M3** 变化时 **`ui_main_oled_line3_quick`**。  
5. **`hold_ms_with_key_poll(OLED_PAGE_HOLD_MS)`**：延时分片；**仅 SoftAP** 时其间会 **`wifi_http_poll`**。  
6. **`s4()`**：**PB13** 信息页，结束后 **`ui_main_oled_sync_invalidate`** 回到主界面。  
7. 循环末尾 **`OLED_DisPlay_On()`** 作唤醒。

---

## 3. 与「黑一下再亮」相关的行为

- 首次进入主界面或从信息页返回会 **整 GRAM 同步一次**；之后传感器区按 **数据变化** 做 **`OLED_RefreshPages`**，闪烁感弱于整屏常刷。

---

## 4. 可调宏（`User/main.c` 顶部）

| 宏 | 含义 |
|----|------|
| `OLED_PAGE_HOLD_MS` | 主循环里「保持当前主界面不重画」的间隔（ms） |
| `POWER_ON_BEEP_MS` | 上电蜂鸣时长 |
| `KEY_ACK_BEEP_MS` | 任一键新按下时的短确认蜂鸣（ms），`0` 关闭 |

传感器数值列改为 **数据变化触发**刷新。

---

## 5. WiFi（二选一）

- **默认 `WIFI_CLOUD_STA=1`（`wifi_cloud.c`）**：ESP8266 **连路由器**，**TCP 上云**，周期 **`AT+CIPSEND`**；手机看数据需打开 **云平台网页**，不是单片机里开网站。配置见 **`Library/wifi_cloud.h`**。  
- **`WIFI_CLOUD_STA=0`**：仍用 **`wifi_http.c`**：手机连热点 **ESP8266-ly** 后浏览器 **http://192.168.4.1/** 或 **:333**；`+IPD` 经 USART1 **环形缓冲** 应答 HTML。

---

## 6. 四键 / 五键切换

在 **`Library/board.h`** 中修改 **`BOARD_4KEY_PAD`**：`0`（默认）= **PB0 加、PB1 减**；`1` = K1 改 **PA7** 加、**PB0** 减。**OLED 冻结功能已删除**。
