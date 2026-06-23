# 厨房环境监测（STM32F103）

基于 **STM32F103C8T6**、**Keil MDK（ARM Compiler 6）** 与 **STM32F10x 标准外设库（SPL）** 的厨房环境监控固件：采集 **DS18B20 温度** 与 **MQ-2 / MQ-5** 模拟气敏通道，在 **0.96" I2C OLED** 上显示阈值与实时值；通过 **ESP8266（USART1，AT 指令）** 上报数据（默认 **STA 连路由器 + TCP 上云**），并支持 **蜂鸣器、LED、继电器（小风扇）** 的报警联动。本仓库定位为 **学习 / 二次开发底板**，非工业认证燃气报警产品。

**延伸阅读**：[OLED_KEYS.md](OLED_KEYS.md)（OLED 分区刷新、按键与主循环关系）、[Library/board.h](Library/board.h)（按键板类型）、[Library/wifi_cloud.h](Library/wifi_cloud.h)（路由器与云端 TCP 配置）。

---

## 功能特性一览

| 类别 | 说明 |
|------|------|
| **温度** | **DS18B20** 单总线，默认 **PA3**，4.7kΩ 上拉 3.3V；失败时 OLED 温度区显示 `--`** |
| **气体模拟量** | **MQ-2** → **ADC1 CH0（PA0）**；**MQ-5** → **ADC1 CH1（PA1）**；固件内换算为 **PPM 量级**（算法见 `MQ2.c` / `mq5.c`） |
| **显示** | **SSD1306 128×64**，软件 I2C **PB6=SCL、PB7=SDA**；主界面固定标签 + 数值分区刷新（`OLED_RefreshPages`），减少整屏闪烁 |
| **报警** | 温度 / MQ2 / MQ5 三路独立 **滞回锁存**；触发时 **蜂鸣器 + PA8 LED + PA12 继电器（低电平吸合）**；MQ 上电后 **前 N 次主循环** 仅允许解除、不允许新触发（预热，见 `ALARM_MQ_ARM_LOOPS`） |
| **阈值编辑** | 四键：**+1 / −1 / 模式（M1→M2→M3）/ 中文信息页**；温度阈 1～99℃，MQ 阈 1～250（与 OLED 显示刻度一致） |
| **无线** | **默认 `WIFI_CLOUD_STA=1`**：ESP8266 **STA** 入网 + **TCP** 周期上报；**`WIFI_CLOUD_STA=0`**：ESP8266 **SoftAP** + 手机浏览器访问 **192.168.4.1** 简易 HTML（见 `wifi_http.c`） |
| **人机** | **PA8** LED、**PA11** 蜂鸣器；可选 **按键确认短鸣**（`KEY_ACK_BEEP_MS`）；`BOARD_4KEY_PAD` 切换 **PA7 作 +1** 的四键模块 |

**湿度占位**：无 DHT；协议与屏上为 **`--`**，`result[0]` 固定 **0**。

---

## 软件架构

### 目录结构（与 `demo.uvprojx` 一致）

| 路径 | 作用 |
|------|------|
| **`User/`** | 应用逻辑：`main.c`（主循环、阈值 UI、OLED 布局、报警）、`board.c`、`oled.c`、`esp8266.c`、`wifi_cloud.c`、`wifi_http.c`、`uart.c`、`adc.c`、`ds18b20.c`、`MQ2.c`、`mq5.c` 等 |
| **`Library/`** | 板级与驱动头文件、`esp8266.h`、`wifi_cloud.h`、`wifi_http.h`、`oled.h`、`mq2.h`、`mq5.h` 等 |
| **`Start/`** | 启动文件、`stm32f10x_conf.h`、`system_stm32f10x.c` |
| **`System/`** | `sys.c/h`、`delay.c/h` 等公共基础 |

### 主循环数据流（`main.c`）

上电完成 **时钟 / NVIC / `board_init` / OLED / MQ2·MQ5 的 ADC（`MQ2_Init`）/ USART1 / `atk_8266_start_trans()`** 等后（**DS18B20 无单独 Init**，在每轮大循环里读），经 **蜂鸣器上电提示** 与 **OLED「WiFi setup」** 进入 **`while(1)`**。每轮大致顺序为（以 **`User/main.c`** 为准）：

1. **`poll_keys_ack_beep()`**：按键边沿短鸣。  
2. **MQ2/MQ5**：`Smog_GetPPM()` / `MQ5_GetPPM()`，并组 **`str_smog` / `str_mq5`**（及本轮 DS18B20 读数前的 **`str_temp`**）。  
3. **阈值 UI**：`Yuzhi_kind_change()`（须在 **DS18B20 约 800ms 转换之前**执行，避免长延时内松手漏检）；若阈值变化且主界面已建立，则 **`main_oled_paint_all_sensor_value_regions()`** + **`OLED_RefreshPages(0,5)`**。  
4. **DS18B20**：`ds18b20_read_temp_c()`，再更新 **`str_temp`**。  
5. 三路阈值字符串、`kitchen_air_quality()`、**`ui_main_oled_line3_quick(kind)`**。  
6. **`result[]` / `str`** 组包完毕。  
7. **报警（在 WiFi 之前）**：`main_alarm_update_latches()` → 蜂鸣器 / LED / 继电器（避免 **`wifi_cloud_periodic()`** 内长时间重连时整轮不执行报警）。  
8. **WiFi**：`wifi_cloud_periodic()`（STA）或 `wifi_http_poll()`（SoftAP）。  
9. **OLED 主界面**：首次 **`ui_main_oled_sync_invalidate()`**；之后 **`main_oled_sensor_values_to_gram_if_changed()`** 差分刷新；**`hold_ms_with_key_poll(OLED_PAGE_HOLD_MS)`**（默认约 2s；**仅 SoftAP 模式**在其分片延时内轮询 `wifi_http_poll`）。  
10. **`s4()`**（PB13 信息页）→ **`memset(str)`**、**`OLED_DisPlay_On()`**。

### 核心模块职责

| 文件 | 职责 |
|------|------|
| **`main.c`** | 主状态机、阈值与 `kind`、OLED 主界面布局与差分刷新、报警滞回、`kitchen_air_quality`、与 WiFi 共用传感器缓冲 |
| **`board.c` / `board.h`** | LED/蜂鸣器/继电器 GPIO；四键输入（含 **`BOARD_4KEY_PAD`**） |
| **`oled.c` / `oled.h`** | SSD1306 软件 I2C、GRAM、`OLED_Refresh` / `OLED_RefreshPages`、中英文字库显示 |
| **`uart.c` / `uart.h`** | USART1 **115200**、**环形 RX**（供 AT 应答与 **`+IPD`** 解析） |
| **`esp8266.c` / `esp8266.h`** | **`atk_8266_send_cmd`**、**`atk_8266_tcp_send`（CIPMUX=1）**、**`atk_8266_tcp_send0`（CIPMUX=0）**；**`atk_8266_start_trans`** 内分支选择云或热点初始化 |
| **`wifi_cloud.c` / `wifi_cloud.h`** | STA：`CWJAP`、单链路 TCP、`CIPSEND` 周期上报、失败重试与断线重连策略 |
| **`wifi_http.c` / `wifi_http.h`** | SoftAP 下简易 **HTTP GET /** 应答 HTML |
| **`ds18b20.c`** | 单总线温度 |
| **`adc.c`** | ADC1 多通道采样配置 |
| **`MQ2.c` / `mq5.c`** | 传感器电压 → PPM 经验公式与阈值标定常量 |

---

## 硬件接线

| 模块 | 连接 STM32 | 备注 |
|------|-------------|------|
| OLED I2C | **PB6** SCL，**PB7** SDA；3.3V / GND | 软件 I2C；**`OLED_I2C_ADDR8_W`**、**`OLED_PIN_STYLE_JKD`** 见 `oled.h` |
| ESP8266-01S | **PA9** → 模块 RX；**PA10** ← 模块 TX；GND；**独立 3.3V** 推荐 | **CH_PD/EN 接高**；波特率 **115200** |
| MQ-2 AO | **PA0** | ADC 输入 ≤3.3V，必要时 **分压** |
| MQ-5 AO | **PA1** | 同上 |
| DS18B20 DQ | **PA3** | **4.7kΩ 上拉 3.3V** |
| 四键 | 默认 **PB0 +1、PB1 −1、PB12 模式、PB13 信息**；GND 共地 | **`BOARD_4KEY_PAD=1`**：**PA7 +1、PB0 −1**；PAD=1 时 **不初始化 PB14** |
| LED | **PA8** | 建议串限流电阻 |
| 蜂鸣器 | **PA11** | 大电流请三极管驱动 |
| 继电器 IN | **PA12** | **低电平吸合**；与报警同步，用于小风扇等 |

---

## 人机交互（按键与 OLED）

- **K1**：当前选中项阈值 **+1**（温度上限 ≤99，MQ 上限 ≤250）。  
- **K2**：当前选中项阈值 **−1**（各路 ≥1）。  
- **K3（PB12）**：在 **M1（温度 Max）/ M2（MQ2 Th）/ M3（MQ5 Th）** 间循环；第 4 行显示 **`M1`～`M3`**。  
- **K4（PB13）**：中文信息页约 **1.5s** 后自动回主界面。  

**OLED 刷新策略**、**`OLED_PAGE_HOLD_MS`** 与 **PB14 不参与按键** 等细节见 **[OLED_KEYS.md](OLED_KEYS.md)**。

---

## 无线通信

### 两种模式对比

| 项目 | **`WIFI_CLOUD_STA=1`（默认）** | **`WIFI_CLOUD_STA=0`** |
|------|-------------------------------|-------------------------|
| ESP8266 角色 | **STA**，连 **无线路由器** | **SoftAP**，SSID 如 **ESP8266-ly** |
| 手机/电脑 | 连 **路由器**；传感器在 **巴法主题消息 `msg`** 里，**不是**打开模块网页 | 连 **模块热点**，浏览器 **http://192.168.4.1/** 或 **:333**（`wifi_http.c` 表格） |
| 主要代码 | **`wifi_cloud.c`** + **`atk_8266_tcp_send0`** / **`atk_8266_send_cmd`** | **`esp8266.c`（CIPSERVER）** + **`wifi_http.c`** |

### STA + TCP 上云（默认，巴法）

1. 在 **`Library/wifi_cloud.h`** 配置 **`WIFI_STA_SSID` / `WIFI_STA_PASS`**、**`WIFI_CLOUD_TCP_HOST` / `WIFI_CLOUD_TCP_PORT`**（默认 **`bemfa.com:8344`**）、**`WIFI_CLOUD_TOPIC_STR`**、**`WIFI_CLOUD_UPLOAD_LOOPS`**、**`WIFI_BEMFA_UID`**。协议见 <https://cloud.bemfa.com/docs/src/tcp.html>。  
2. 上电流程：`AT` → **`AT+CWMODE=1`** → **`AT+CWJAP`** → **`AT+CIPMUX=0`** → **`AT+CIPSTART="TCP","host",port`** → **`cmd=1` 订阅** → 周期 **`AT+CIPSEND`** 发 **`cmd=2&uid=…&topic=…&msg=…`**。  
3. **`msg`**：6 个逗号分隔整数；先发 **`topic=根+后缀`**（默认 **`/up`**），可选再发根主题（**`WIFI_BEMFA_CMD2_PUBLISH_ROOT_ALSO`**）。**`WIFI_CLOUD_UPLOAD_LOOPS`** 默认 **3**。  
4. 发送失败会 **`CIPCLOSE`** 并重连 TCP；长期失败约 **5 个主循环周期** 再 **`wifi_cloud_sta_boot`**。  
5. **私钥为空**：走自建 **`主题&msg=…`** 文本行（仍经 TCP）。**MQTT** 备选代码在 **`wifi_cloud.c`** 的 **`#if 0`** 中。

### SoftAP + 本地网页（`WIFI_CLOUD_STA=0`）

- 固件创建热点，浏览器访问模块 **网关 IP**（常见 **192.168.4.1**，部分固件端口 **333**）。  
- **`wifi_http.c`** 在 USART1 **环形缓冲** 中查找 **`+IPD`**，对 **GET** 返回简易 HTML 表格。

### 与上位机字符串（`main.c` 中 `str` / `result[]`）

- **`result[]`**：`[0]` 湿度占位 **0**；**[1]～[6]** 分别为温度、MQ2 取整、MQ5 取整、温度阈、MQ2 阈、MQ5 阈。  
- **`str`**：上述整数空格拼接，尾部可补占位 **0**（便于串口助手或上位机抓包）；若需 **下行改阈值**，可在 `main.c` 中自行增加 USART 解析逻辑（当前固件以 **按键** 改阈值为主）。

---

## 编译与下载（Keil）

- 打开 **`demo.uvprojx`**；芯片 **STM32F103C8** 对应 **64KB Flash → MD** 启动文件（如 `startup_stm32f10x_md.s`）。  
- 预定义宏：**`STM32F10X_MD`**、**`USE_STDPERIPH_DRIVER`**（见工程配置）。  
- **`printf`** 在 **`main.c`** 中空实现（**`fputc`**），**USART1 专用于 ESP8266**，勿再接 USB 转串口共线调试打印。  
- **Lite 授权** 下代码体积约 **32KB** 上限（**L6047U**）；可开 **MicroLIB**、**-Oz** 或升级授权。  
- 下载算法选 **STM32F10x 64KB**；失败时尝试 **Full Chip Erase**、降低 SWD 时钟、**BOOT0=0**。

---

## 常用可配置宏（可在 `main.c` / `wifi_cloud.h` / `board.h` / `oled.h` 或 Keil 预定义中修改）

| 宏 | 默认含义 | 位置提示 |
|----|----------|----------|
| **`WIFI_CLOUD_STA`** | `1`：STA 上云；`0`：SoftAP 网页 | **`wifi_cloud.h`** |
| **`WIFI_BEMFA_UID`** | 巴法私钥；空字符串则不上报 `cmd=1/cmd=2` | **`wifi_cloud.h`** |
| **`OLED_PAGE_HOLD_MS`** | 主循环尾部延时（ms），影响采样/上云节奏 | **`main.c`** |
| **`OLED_SEGCOM_ALT` / `OLED_I2C_ADDR8_W` / `OLED_PIN_STYLE_JKD`** | 屏扫描方向、I2C 地址、PB6/7 或 PB8/9 | **`oled.h`** |
| **`BOARD_4KEY_PAD`** | 四键排线版本 | **`board.h`** |
| **`KEY_ACK_BEEP_MS`** | 按键边沿短鸣；`0` 关闭 | **`main.c`** |
| **`YUZHI_STEP`** | 阈值加减步长（默认 **1**）；需 **±2** 时 Keil 加 **`-DYUZHI_STEP=2`** | **`main.c`** |
| **`BEEP_GPIO_DRIVE_ON_HIGH`** | `1`（默认）：PA11 高电平驱动蜂鸣器；`0`：低电平导通型 | **`board.h`** |
| **`ALARM_HYST_MQ` / `ALARM_HYST_TEMP_C`** | MQ / 温度报警滞回 | **`main.c`** |
| **`ALARM_MQ_ARM_LOOPS`** | 上电后多少轮主循环后才允许 **新** MQ 报警触发；**大于 `ALARM_MQ_ARM_LOOPS_PUBLISH_CAP`（默认 40）时按 0 处理**，防 Keil 遗留 90 等导致十几分钟不报 | **`main.c`** |
| **`POWER_ON_BEEP_MS`** | 上电蜂鸣时长 | **`main.c`** |

---

## MQ 标定

- **MQ-2**：`MQ2.c` 中 **R0** 等参数。  
- **MQ-5**：`mq5.c` 中 **MQ5_R0** 与曲线系数。  

须在洁净、通风、传感器预热稳定后按手册微调；改 ADC 引脚时请同步 **`adc.c`、`board.h`、传感器源文件** 等。

---

## 未接模块或异常时的表现

| 情况 | 常见现象 |
|------|----------|
| **ESP8266** | AT 超时；**`g_wifi_module_ok==0`** 时 OLED **WF:** 为 **`--`**；本地测量与报警仍可能运行 |
| **OLED** | 无显示；检查 **I2C 地址 / 接线 / `OLED_SEGCOM_ALT`** |
| **DS18B20** | 读温失败，显示 **`--`**；温度报警锁存按代码清除 |
| **MQ-2 / MQ-5** | 噪声导致 PPM 跳变、误报；依赖 **`ALARM_MQ_ARM_LOOPS`** 与滞回缓解 |

电气损伤多来自 **超压进 ADC、大电流直驱 GPIO、电源反接** 等设计问题，请参阅 **STM32F103 数据手册**。

---

## 安全与免责（重要）

本仓库为 **学习/开发用固件示例**，**不构成**工业燃气报警、消防或人身安全防护的合格产品认证方案。

- **MQ 类传感器**需预热、标定，受环境影响大；**不能**单独作为生命安全的唯一依据。  
- 代码中 **无独立看门狗**；若外设死锁导致主循环卡死，请自行评估 **IWDG/WWDG** 与硬件保护。  
- **蜂鸣器 / 继电器** 长时间大电流请使用 **三极管/MOS** 与合适电源。  

使用本工程前，请结合 **原理图、电源能力、传感器手册** 自行验证；因接线、供电或误用导致的损坏或后果，由使用者自行承担。
