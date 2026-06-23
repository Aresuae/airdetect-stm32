# 四键模块：引脚定义与各键功能说明

本文档依据当前工程中的 `Library/board.h`、`User/board.c`、`User/main.c` 整理，便于接线、改宏与理解人机交互。

---

## 1. 电气与扫描方式

- 按键 GPIO 配置为 **内部上拉输入**（`GPIO_Mode_IPU`），**按下为低电平**（引脚被拉到 GND）。
- 代码里用 `GPIO_ReadInputDataBit(...) == Bit_RESET` 表示 **当前键被按下**。
- 引脚需与板子 **共地（GND）**。

---

## 2. 引脚定义（两种板型宏）

由 **`BOARD_4KEY_PAD`** 控制（在 `board.h` 中默认 `0`，Keil 里可用 `-DBOARD_4KEY_PAD=1` 切换）。

### 2.1 `BOARD_4KEY_PAD = 0`（默认，常见四键独立按键排针）

| 逻辑名（代码宏） | 引脚 | 典型功能名（说明） |
|------------------|------|---------------------|
| **KEY_ADD**（+） | **PB0** | 当前编辑项阈值 **加**（步长 **`YUZHI_STEP`**，默认 1） |
| **KEY_SUB**（−） | **PB1** | 当前编辑项阈值 **减**（同上） |
| **KEY_MODE**（模式） | **PB12** | 切换当前编辑的阈值类型 **M1 ↔ M2 ↔ M3** |
| **KEY_INFO**（信息） | **PB13** | 进入 **中文信息全屏页**，约 1.5s 后回到主界面 |

此外，默认会把 **PB14** 初始化为上拉输入（兼容旧底板走线），**固件不将 PB14 当作功能键**（无按键逻辑）。

定义见：

```16:24:g:\airdetect\Library\board.h
#if BOARD_4KEY_PAD
#define KEY_ADD_DOWN     (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_7) == Bit_RESET)
#define KEY_SUB_DOWN     (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0) == Bit_RESET)
#else
#define KEY_ADD_DOWN     (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0) == Bit_RESET)
#define KEY_SUB_DOWN     (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_1) == Bit_RESET)
#endif
#define KEY_MODE_DOWN    (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_12) == Bit_RESET)
#define KEY_INFO_DOWN    (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_13) == Bit_RESET)
```

### 2.2 `BOARD_4KEY_PAD = 1`（+1 键改到 PA7 的模块）

| 逻辑名 | 引脚 | 说明 |
|--------|------|------|
| **KEY_ADD**（+1） | **PA7** | 同上，阈值 +1 |
| **KEY_SUB**（−1） | **PB0** | 同上，阈值 −1（注意与默认板型相比 PB1 不再作 −1） |
| **KEY_MODE** | **PB12** | 同上 |
| **KEY_INFO** | **PB13** | 同上 |

此模式下 **不初始化 PB14 为按键输入**，避免悬空误读（见 `board.c` 注释）。

初始化差异见：

```17:33:g:\airdetect\User\board.c
#if BOARD_4KEY_PAD
	/* 仅 PAD=1：K1 在 PA7（阈值 +1），上拉、按下接 GND。 */
	g.GPIO_Pin = GPIO_Pin_7;
	g.GPIO_Mode = GPIO_Mode_IPU;
	g.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &g);
#endif

#if BOARD_4KEY_PAD
	/* 四键：PB0/PB12/PB13 + 未接线的 PB1 上拉。PB14 不参与按键功能、不初始化以免悬空误读。 */
	g.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_12 | GPIO_Pin_13;
#else
	g.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14;
#endif
	g.GPIO_Mode = GPIO_Mode_IPU;
```

---

## 3. 各键在程序中的功能（详细）

主循环中按键相关顺序概览（与 `while(1)` 一致）：**`poll_keys_ack_beep()`** → **MQ2/MQ5 采样** → **`Yuzhi_kind_change()`**（阈值与 M1/M2/M3；**在 DS18B20 约 800ms 转换之前**，避免长延时内松手漏检）→ **DS18B20** → 组串 / **`ui_main_oled_line3_quick`** → **`result[]`/`str`** → **`main_alarm_update_latches` 与蜂鸣器/灯/继电器**（在 WiFi 之前，避免 STA 重连阻塞整轮）→ **WiFi** → OLED 差分刷新 → **`hold_ms_with_key_poll`** → **`s4()`**。详见 **`User/main.c`**。

### 3.0 排针上「第几个键」和代码里谁对应（必读）

固件 **没有长按、没有双击检测**：只有「本帧是否按下」；所谓「长按」在电路上若一直为低，会被当成 **多帧连续按下**。

| 常见丝印 / 习惯叫法 | `BOARD_4KEY_PAD=0`（默认） | 代码宏 | 在阈值界面里的作用 |
|---------------------|----------------------------|--------|---------------------|
| **第 1 个键 / K1** | **PB0** | **`KEY_ADD`** | 当前 **M1/M2/M3** 下对阈值 **加**（步长见 **`YUZHI_STEP`**，默认 **1**，可 Keil 设 **`-DYUZHI_STEP=2`**） |
| **第 2 个键 / K2** | **PB1** | **`KEY_SUB`** | 当前 **M1/M2/M3** 下对阈值 **减**（同上步长） |
| **第 3 个键 / K3** | **PB12** | **`KEY_MODE`** | **短按一下松手**：切换 **M1→M2→M3→M1**（见下节边沿逻辑）；**不要长时间按住不放** |
| **第 4 个键 / K4** | **PB13** | **`KEY_INFO`** | 进入中文信息页约 **1.5s** |

`BOARD_4KEY_PAD=1` 时：**+1 在 PA7**，**−1 在 PB0**，PB12/PB13 不变（见 §2.2）。

**和屏上哪一行对应**：只有 **M2** 时加减才改 **MQ2 的 Hi（原 Th）**；**M1** 改温度 **Max**；**M3** 改 **MQ5 的 Hi**。若你按住 PB12 不放，旧固件会乱切 M1/M2/M3；**当前固件**仅在 PB12 **由松变按的边沿**切换一次。

### 3.1 +1 键（`KEY_ADD_DOWN`）与 −1 键（`KEY_SUB_DOWN`）

实现函数 **`Yuzhi_change()`**（见 **`User/main.c`**）：在当前 **`kind`** 选中的阈值上 **加 / 减**，步长为 **`YUZHI_STEP`**（默认 **1**），并夹在 **1～max_v**。

- **温度阈值** `Temperature_yu`：范围 **1～99**（单位 ℃，与 `Max:` 行对应）。
- **MQ2 阈值** `Smog_yu`、**MQ5 阈值** `MQ5_yu`：范围 **1～250**（与屏上 **Hi:** 列一致，与算法里 `Smog_ppm` / `MQ5_ppm` 比较；非计量级 PPM）。

具体改哪一个变量，由 **`kind`（M1/M2/M3）** 决定（见 §3.2）。

### 3.2 模式键（`KEY_MODE_DOWN`，PB12）——切换 M1 / M2 / M3

实现函数 **`Yuzhi_kind_change()`**（见 **`User/main.c`**）：

- **`kind == 1`（M1）**：加减键改 **温度报警上限** `Temperature_yu`（屏上 **Max:**）。
- **`kind == 2`（M2）**：加减键改 **MQ2 阈值** `Smog_yu`（屏上 **mq2:** 行 **Hi:**）。
- **`kind == 3`（M3）**：加减键改 **MQ5 阈值** `MQ5_yu`（屏上 **mq5:** 行 **Hi:**）。

**PB12 为按下边沿切换**：每 **短按松手一次**，`kind` 才 **1→2→3→1** 走一步；第 4 行显示 **`M1`/`M2`/`M3`**。按住 PB12 不松手 **不会**再快速轮换。

**与报警灯（PA8）**：由 **`main_alarm_apply_outputs()`** 统一控制；阈值编辑时短按加减仅 **有键时短暂点亮 PA8** 作反馈（见源码）。

### 3.3 信息键（`KEY_INFO_DOWN`，PB13）——中文说明全屏

实现函数 **`s4()`**：若检测到 PB13 按下，则 **清屏**，按当前 **`kind`** 与 **`quality`（空气质量档位）** 显示多行 **中文字库内容**，然后 **`delay_ms(1500)`** 约 **1.5 秒**，再调用 **`ui_main_oled_sync_invalidate(kind)`** 恢复主界面布局。

```178:244:g:\airdetect\User\main.c
void s4(int kind, char *str_shidu, char *str_temp, char *str_smog, char *str_mq5, char *str_temp_yu, char *str_smog_yu, char *str_mq5_yu, u8 quality)
{
	if (KEY_INFO_DOWN) {
		LED_ON();
		OLED_Clear();
		/* ... OLED_ShowChinese3 / ShowChinese2 / ShowString 按 kind、quality 分支 ... */
		delay_ms(1500);

		ui_main_oled_sync_invalidate((u8)kind);

		LED_OFF();
	}
	/* Do not LED_OFF here: main-loop alarm may need PA8 on while buzzer is on. */
}
```

- **`kind`** 决定信息页里突出 **温度 / MQ2 / MQ5** 中哪一种阈值说明（`switch (kind)` 分支）。
- **`quality`** 由 `kitchen_air_quality()` 根据传感器算出的 **空气质量等级（1/2/3）** 决定首行部分汉字显示。

### 3.4 任意键边沿：短鸣确认（`KEY_ACK_BEEP_MS`）

**`poll_keys_ack_beep()`** 在每轮主循环开头调用：对四键做 **位图编码**，检测 **由松到按的上升沿**（新按下），若 **`KEY_ACK_BEEP_MS > 0`**，则 **蜂鸣器响一小段时间**，便于不接屏时确认键值被扫到。

```284:313:g:\airdetect\User\main.c
static u8 key_bits_now(void)
{
	u8 m = 0;

	if (KEY_ADD_DOWN)
		m |= 1u;
	if (KEY_SUB_DOWN)
		m |= 2u;
	if (KEY_MODE_DOWN)
		m |= 4u;
	if (KEY_INFO_DOWN)
		m |= 8u;
	return m;
}

/* Rising-edge on any key: short beep so wiring / GPIO can be heard without OLED. */
static void poll_keys_ack_beep(void)
{
	u8 now = key_bits_now();
	u8 rising = (u8)(now & (u8)(~s_keys_prev));

	s_keys_prev = now;
#if KEY_ACK_BEEP_MS > 0
	if (rising != 0u) {
		BEEP_ON();
		delay_ms((u16)KEY_ACK_BEEP_MS);
		BEEP_OFF();
	}
#endif
}
```

默认 **`KEY_ACK_BEEP_MS`** 在 `main.c` 为 **50** ms；设为 **0** 可关闭该短鸣。

上电后 **`main()`** 会执行 **`s_keys_prev = key_bits_now()`**，避免 **上电瞬间因按键默认电平误判** 而误响一次。

---

## 4. 主循环节奏与「长按」说明

本工程 **未实现长按计时**（没有「长按 2 秒进入某菜单」之类逻辑）。每轮循环末尾有 **`hold_ms_with_key_poll(OLED_PAGE_HOLD_MS)`**（默认 **2000 ms**），且本轮前面还有 **DS18B20 约 800ms**、MQ 采样等，故 **整轮周期多为约 3 s + `OLED_PAGE_HOLD_MS` 量级**。

- **加减键**：每轮若一直按住，**每轮只步进一次**（受主循环周期限制，不是毫秒级连发）。
- **PB12 模式键**：**仅在松→按边沿切换 M1/M2/M3**；若你「长按」理解为一直按着，**不会**连续切模式（与旧版不同）。

若需更灵敏的按键，可减小 **`OLED_PAGE_HOLD_MS`**（`main.c` 或 Keil `-D`），并注意 WiFi 文档说明。

---

## 5. 巴法云 TCP：网页上看不到数据时要额外配什么

固件侧（已实现）：**STA 连路由器** → **`bemfa.com:8344` TCP** → **`cmd=1` 订阅** → 周期 **`cmd=2`**（**`AT+CIPSEND`**，见 **`User/wifi_cloud.c`**）。**MQTT** 备选在 **`wifi_cloud.c`** 的 **`#if 0`**。

你在 **巴法控制台 / 可视化网页** 上还要保证与固件 **完全一致**：

1. **私钥**：**`WIFI_BEMFA_UID`** 与控制台 **私钥** 一致（**`cmd=1`/`cmd=2` 的 uid**）。
2. **主题名**：**`WIFI_CLOUD_TOPIC_STR`** 与控制台 **TCP 设备云** 主题一致（区分大小写）。  
3. **`cmd=2` 的 topic 后缀**（`WIFI_BEMFA_CMD2_TOPIC_SUFFIX`）：默认 **`/up`**；有后缀时 **`cmd=1`** 会订 **`根,根+后缀`**；**`cmd=2`** 先发 **`根+后缀`**，可选再发根主题（**`WIFI_BEMFA_CMD2_PUBLISH_ROOT_ALSO`**）。
4. **`msg` 格式**：6 个逗号分隔整数（温度无效为 **0**；MQ 为 **读数×100**）。
5. **控制台**：**TCP 设备云**；**数据表格** 可能与 **付费数据存储** 有关。
6. **仍无数据**：OLED **WF:OK**；串口可看 **`cmd=2`** 文本与 **`cmd=2&res=1`**；路由器 **2.4G**、SSID/密码与 **`wifi_cloud.h`** 一致。

### 5.1 巴法控制台（TCP）

1. 顶部选 **「TCP 设备云」**。  
2. 点进主题，看 **数据表格** / 可视化绑定。  
3. **「输入消息 → 发送」** 为 **下行测试**。

---

## 6. 与其它文档的关系

- **`OLED_KEYS.md`**：侧重主循环顺序、宏 `OLED_PAGE_HOLD_MS` / `KEY_ACK_BEEP_MS`、WiFi 模式与 PB14 说明。
- **`README.md`**：工程总览与目录。

本文档专门汇总 **引脚表** 与 **四键功能与源码对应关系**。

---

## 7. 快速核对清单

1. 默认板型：**PB0 +1，PB1 −1，PB12 模式，PB13 信息**；内部上拉，按下接 GND。  
2. 改 **`BOARD_4KEY_PAD=1`** 时：**+1 改为 PA7，−1 为 PB0**。  
3. 阈值 **仅存 RAM**，复位后恢复默认（见 `README.md` / `main_alarm_thresholds_reset_defaults`）。  
4. **PB14** 仅在 **`BOARD_4KEY_PAD=0`** 时上拉初始化，**不作按键**。  
5. 屏上 **Hi:** 为 MQ 报警上限（原 Th 含义）；步长用 **`YUZHI_STEP`**。  
6. **MQ5 读数 9999** 多为 AO 悬空/断路导致公式顶格；会触发 **MQ5 锁存**且旧逻辑下 **难以低于滞回释放线** 致蜂鸣器常响——当前固件对「顶格且阈正常」会 **清 MQ5 锁存**；请检查 **PA1 与 MQ5 AO** 接线。
