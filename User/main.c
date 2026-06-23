#include "sys.h"
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "delay.h"
#include "board.h"
#include "uart.h"
#include "ds18b20.h"
#include "mq2.h"
#include "mq5.h"
#include "esp8266.h"
#include "wifi_cloud.h"
#include "wifi_http.h"
#include "oled.h"

/*
 * After the main OLED frame is drawn, keep it unchanged for OLED_PAGE_HOLD_MS.
 * Larger value => slower full-screen updates. Override with -D in Keil if needed.
 */
#ifndef OLED_PAGE_HOLD_MS
#define OLED_PAGE_HOLD_MS 2000
#endif
/* Power-on beeper duration (ms); then normal application logic runs. 两线蜂鸣器直挂 PA11 时不宜过长。 */
#ifndef POWER_ON_BEEP_MS
#define POWER_ON_BEEP_MS 500
#endif
/* Short beep when any front-panel key is newly pressed (edge); 0 = disabled. */
#ifndef KEY_ACK_BEEP_MS
#define KEY_ACK_BEEP_MS 50
#endif
/*
 * 有源蜂鸣器两线「正→PA11、负→GND」且高电平响：IO 不宜长时间大电流灌蜂鸣器。
 * 非 0：报警时蜂鸣器与 PA8 报警灯同相，按主循环奇偶轮亮/灭（约各占一半时间，减轻供电压力）。
 * 继电器 PA12 报警时仍常吸合（避免负载反复通断）。若日后三极管驱动蜂鸣且灯可常亮，加 -DALARM_BEEP_SLOW_PULSE=0
 */
#ifndef ALARM_BEEP_SLOW_PULSE
#define ALARM_BEEP_SLOW_PULSE 1u
#endif
/* Buzzer hysteresis: clear MQ latch when ppm < limit - ALARM_HYST_MQ (same scale as *_yu). */
#ifndef ALARM_HYST_MQ
#define ALARM_HYST_MQ 20.0f
#endif
/* Temperature latch clears when temp < Temperature_yu - this many degrees C. */
#ifndef ALARM_HYST_TEMP_C
#define ALARM_HYST_TEMP_C 2
#endif
/*
 * 上电后前 N 轮主循环：禁止「新产生」MQ2/MQ5 报警锁存（消警仍允许）。减轻传感器预热抖动。
 * 一轮约 OLED_PAGE_HOLD_MS（默认 2000ms）+ 采样/WiFi，N=90 时约 3 分钟才允许超阈拉警，易被误以为坏了。
 * 需要一上电就允许 MQ 报警：Keil 预定义 -DALARM_MQ_ARM_LOOPS=0
 * 若 Keil 里仍写 N=90 等较大值，超过 ALARM_MQ_ARM_LOOPS_PUBLISH_CAP 会按 0 处理；未满时明显超阈仍可见下方「125%」旁路。
 */
#ifndef ALARM_MQ_ARM_LOOPS
#define ALARM_MQ_ARM_LOOPS 10u   /* mq传感器锁定时长*/
#endif
/*
 * Keil 里若仍留着旧版「预热 N 轮」（如 90），MQ 会十几分钟不报。
 * 超过 ALARM_MQ_ARM_LOOPS_PUBLISH_CAP 的 N 视为误配，按 0 轮处理（上电即允许 MQ 新报警）。
 */
#ifndef ALARM_MQ_ARM_LOOPS_PUBLISH_CAP
#define ALARM_MQ_ARM_LOOPS_PUBLISH_CAP 40u
#endif
/* Power-on / reset: alarm limits and edit mode (no NVM — each MCU reset reloads these). */
#ifndef DEFAULT_TEMPERATURE_YU
#define DEFAULT_TEMPERATURE_YU 40u
#endif
#ifndef DEFAULT_SMOG_YU
#define DEFAULT_SMOG_YU 50u   /* mq传感器阈值*/
#endif
#ifndef DEFAULT_MQ5_YU
#define DEFAULT_MQ5_YU 40u
#endif
/* 阈值加减步长（默认 1；需要 ±2 时在 Keil 加 -DYUZHI_STEP=2） */
#ifndef YUZHI_STEP
#define YUZHI_STEP 1u
#endif

/*
 * 16px 宽字符=8px。动态区右移且 ClearGramSpan 仅擦数值窄带，避免循环里擦掉左侧固定标签。
 * 温度值 48 起 24px；"C"72、"Max:"80；温度上限 112 起 16px（%2u）。
 * MQ 读数 %05.2f：x=32 宽 40px（至 71）；「Th:」x=72；阈值 %3u@96（至 119，留右边距）。
 * 阈值刷新从 Th: 起擦到屏右，避免位数变少留残影。
 */
#define OLED_MAIN_X_TEMP_V     48u
#define OLED_MAIN_X_TEMP_V_W   24u
#define OLED_MAIN_X_TEMPMAX_V  112u
#define OLED_MAIN_X_TEMPMAX_W  24u
#define OLED_MAIN_X_MQ2_V       32u
#define OLED_MAIN_X_MQ2_VAL_W   40u /* 5 字符 ×8，配合 %05.2f */
#define OLED_MAIN_X_MQ_TH_LABEL_X  72u /* 与固定标签 "Th:" 一致 */
#define OLED_MAIN_X_MQ_TH_STRIP_W  (128u - OLED_MAIN_X_MQ_TH_LABEL_X)
#define OLED_MAIN_X_MQ2TH_V        96u /* 阈值数字起点（Mq5 同） */
#define OLED_MAIN_X_MQ5TH_V        96u
#define OLED_MAIN_X_MQ5_V       32u
#define OLED_MAIN_X_MQ5_VAL_W   40u
#define OLED_MAIN_X_WF_TAIL   24u  /* after "WF:" (3*8) */

static void ui_main_oled_sync_invalidate(u8 edit_kind);
static void ui_main_oled_paint_static_labels(void);
static void main_oled_paint_all_sensor_value_regions(void);
static void main_oled_redraw_mq_th_row(u8 y_px, const char *th_num3);
static void main_oled_snap_value_caches_from_globals(void);
static void main_oled_sensor_values_to_gram_if_changed(void);
static void main_oled_line3_tail_to_gram(u8 edit_kind);
static void ui_main_oled_line3_quick(u8 edit_kind);
static void hold_ms_with_key_poll(u16 ms);
static u8 key_bits_now(void);
static void poll_keys_ack_beep(void);
static void main_alarm_thresholds_reset_defaults(void);
static void main_alarm_apply_outputs(void);

/* Regional OLED: static labels in GRAM after sync_invalidate only; values use RefreshPages. */
static u8 s_oled_main_has_screen = 0;
static u8 s_prev_kind_line3 = 0xFF;
static u8 s_prev_wifi_line3 = 0xFF;

/* Last displayed sensor / limit values — OLED rows refresh only when these diverge. */
static int last_temp = -100;
static u8 last_temp_ok = 0xFF;
static int last_mq2 = -1000; /* Smog_ppm * 100 rounded */
static int last_mq5 = -1000; /* MQ5_ppm * 100 rounded */
static u8 last_temp_yu = 0xFF;
static u8 last_mq2_yu = 0xFF;
static u8 last_mq5_yu = 0xFF;

/* Updated each super-loop iteration in main(); OLED delta helpers read these. */
static float Smog_ppm;
static float MQ5_ppm;

/* Key scan snapshot for edge-detected ack beep (K1..K4 per board.h). */
static u8 s_keys_prev;

/* Buzzer: separate hysteresis latches per channel (trigger at limit, clear below limit - delta). */
static u8 s_alarm_latch_mq5;
static u8 s_alarm_latch_mq2;
static u8 s_alarm_latch_temp;
static u32 s_main_loop_count;

/* Empty fputc: USART1 is used by ESP8266; printf must not hijack it. */
int fputc(int ch, FILE *F) 
{
	(void)F;
	(void)ch;
	return ch;
}

/*
 * Single-threshold nudge: KEY_ADD (+1) / KEY_SUB (−1) 引脚见 board.h（默认 PB0/PB1；PAD=1 时 +1 在 PA7、−1 在 PB0）。PB12 选中项。
 * Temperature_yu max 99 (C); Smog_yu / MQ5_yu max 250 (MQ2/MQ5 scaled values on OLED).
 * Buzzer in main(): hysteresis latches — trip at >= limit, clear when reading drops enough below.
 */
void Yuzhi_change(u8 *yuzhi, u8 max_v)
{
	u8 led = 0;
	u8 step = (u8)YUZHI_STEP;

	if (step == 0u)
		step = 1u;

	if (KEY_ADD_DOWN && (u16)*yuzhi + (u16)step <= (u16)max_v) {
		*yuzhi = (u8)((u16)*yuzhi + (u16)step);
		led = 1;
	}
	if (KEY_SUB_DOWN) {
		if (*yuzhi > step) {
			*yuzhi = (u8)((u16)*yuzhi - (u16)step);
			led = 1;
		} else if (*yuzhi > 1u) {
			*yuzhi = 1u;
			led = 1;
		}
	}
	/* 仅在有键时亮一下；勿每轮 LED_OFF，否则与后面报警 PA8 竞争 */
	if (led)
		LED_ON();
}

/*
 * All three alarm limits are editable: PB12 cycles edit target kind —
 *   1 -> Temperature_yu (temp line Max:), 2 -> Smog_yu (MQ2 Th:), 3 -> MQ5_yu (MQ5 Th:).
 * KEY_ADD / KEY_SUB adjust the active *_yu. OLED line 4 shows M1 / M2 / M3 for current target.
 *
 * PB12 须做「按下边沿」切换 M1/M2/M3：原先按住时每轮 kind++，几秒内 1/2/3 乱切，
 * 加减实际改到温度或其它阈值，屏上 Th 看似不变、首字符像被乱改。
 */
void Yuzhi_kind_change(u8 *kind, u8 *wendu_yu, u8 *yanwu_yu, u8 *mq5_yu)
{
	static u8 s_pb12_synced;
	static u8 s_pb12_was_down;
	u8 pb12 = KEY_MODE_DOWN ? 1u : 0u;
	u8 pb12_edge;

	if (s_pb12_synced == 0u) {
		s_pb12_was_down = pb12;
		s_pb12_synced = 1u;
	}
	pb12_edge = (pb12 != 0u && s_pb12_was_down == 0u) ? 1u : 0u;
	s_pb12_was_down = pb12;

	switch (*kind) {
	case 1:
		Yuzhi_change(wendu_yu, 99);
		break;
	case 2:
		Yuzhi_change(yanwu_yu, 250);
		break;
	case 3:
		Yuzhi_change(mq5_yu, 250);
		break;
	default:
		break;
	}

	if (pb12 != 0u)
		LED_ON();

	if (pb12_edge != 0u) {
		if (*kind < 3u)
			(*kind)++;
		else
			*kind = 1u;
	}
	/* 未按 PB12 时不关 PA8：由 main_alarm_apply_outputs() 统一决定（报警 / 空闲） */
}

/* PB13: Chinese info page; ~1.5s then restore main UI (line 4 固定 RUN). */
void s4(int kind, char *str_shidu, char *str_temp, char *str_smog, char *str_mq5, char *str_temp_yu, char *str_smog_yu, char *str_mq5_yu, u8 quality)
{
	if (KEY_INFO_DOWN) {
		LED_ON();
		OLED_Clear();
		OLED_ShowChinese3(0, 0, 6, 16);
		OLED_ShowChinese3(18, 0, 7, 16);
		OLED_ShowChinese3(36, 0, 8, 16);
		OLED_ShowChinese3(54, 0, 9, 16);
		switch (quality) {
		case 1:
			OLED_ShowChinese3(72, 0, 10, 16);
			OLED_Refresh();
			break;
		case 2:
			OLED_ShowChinese3(72, 0, 11, 16);
			OLED_Refresh();
			break;
		case 3:
			OLED_ShowChinese3(72, 0, 12, 16);
			OLED_Refresh();
			break;
		default:
			break;
		}

		OLED_ShowChinese3(0, 16, 0, 16);
		OLED_ShowChinese3(18, 16, 1, 16);
		OLED_ShowChinese3(36, 16, 2, 16);
		OLED_ShowChinese3(54, 16, 3, 16);
		OLED_ShowChinese3(72, 16, 4, 16);
		OLED_ShowChinese3(90, 16, 5, 16);

		switch (kind) {
		case 1:
			OLED_ShowChinese2(0, 32, 0, 16);
			OLED_ShowChinese2(18, 32, 2, 16);
			OLED_ShowChinese2(36, 32, 6, 16);
			OLED_ShowChinese2(54, 32, 7, 16);
			OLED_Refresh();
			break;
		case 2:
			OLED_ShowString(0, 32, "MQ2", 16);
			OLED_ShowChinese2(36, 32, 6, 16);
			OLED_ShowChinese2(54, 32, 7, 16);
			OLED_Refresh();
			break;
		case 3:
			OLED_ShowString(0, 32, "MQ5", 16);
			OLED_ShowChinese2(36, 32, 6, 16);
			OLED_ShowChinese2(54, 32, 7, 16);
			OLED_Refresh();
			break;
		default:
			break;
		}
		OLED_Refresh();

		delay_ms(1500);

		ui_main_oled_sync_invalidate((u8)kind);

		LED_OFF();
	}
	/* Do not LED_OFF here: main-loop alarm may need PA8 on while buzzer is on. */
}

u8 kind = 1;
u8 Temperature_yu;
u8 Smog_yu;
u8 MQ5_yu;
u8 quality = 1;

int result[] = {0, 0, 0, 0, 0, 0, 0};
#define WIFI_PAYLOAD_BUF 160
char str[WIFI_PAYLOAD_BUF];

char str_shidu[10];
char str_temp[10];
char str_smog[10];
char str_mq5[10];
char str_temp_yu[10];
char str_smog_yu[10];
char str_mq5_yu[10];

static int s_temp_c = 25;
static u8 s_temp_ok = 0;

/* Chunked delay_ms during OLED hold (keeps loop responsive vs one long delay). */
static void hold_ms_with_key_poll(u16 ms)
{
	u16 left = ms;

	while (left != 0) {
		u16 step = (left > 25u) ? 25u : left;

		delay_ms(step);
		left = (u16)(left - step);
#if !WIFI_CLOUD_STA
		/* Long hold would starve +IPD handling; keep SoftAP HTTP responsive. */
		wifi_http_poll(str_temp, str_smog, str_mq5, s_temp_ok);
#endif
	}
}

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
	/*
	 * 任一路报警锁存为 1 时不要在这里 BEEP_OFF：两线有源蜂鸣器常挂在 PA11 上，
	 * 引脚电流裕量小，报警期间再被按键应答拉低可能影响后续「持续响」观感。
	 */
	if (rising != 0u && s_alarm_latch_mq5 == 0u && s_alarm_latch_mq2 == 0u &&
	    s_alarm_latch_temp == 0u) {
		BEEP_ON();
		delay_ms((u16)KEY_ACK_BEEP_MS);
		BEEP_OFF();
	}
#endif
}

/*
 * Build four fixed-width lines so label columns stay stable; value columns use
 * padded fields for partial clears (OLED_ClearGramSpan16)，不擦除左侧固定标签。
 */
static void main_oled_fill_line_bufs(char *l0, size_t n0, char *l1, size_t n1, char *l2, size_t n2,
    char *l3, size_t n3, u8 edit_kind)
{
	const char *wf = g_wifi_module_ok ? "OK" : "--";
	const char *hold = "RUN ";

	/* 仅用 line4 的 l3；l0..l2 供将来整行刷新（勿用 %%5.5s 截断 MQ 字符串，≥100 会错） */
	if (!s_temp_ok)
		snprintf(l0, n0, "Temp: --C Max:%2u", (unsigned)Temperature_yu);
	else
		snprintf(l0, n0, "Temp:%3dC Max:%2u", s_temp_c, (unsigned)Temperature_yu);
	snprintf(l1, n1, "Mq2:%05.2f Th:%3u", Smog_ppm, (unsigned)Smog_yu);
	snprintf(l2, n2, "Mq5:%05.2f Th:%3u", MQ5_ppm, (unsigned)MQ5_yu);
	snprintf(l3, n3, "WF:%s M%u %s", wf, (unsigned)edit_kind, hold);
}

/*
 * Static template only（温度行 + Mq2/Mq5 与 Th: + WF:）. Caller must clear GRAM first
 * on full invalidation; steady-state code must never call this (labels stay in GRAM).
 */
static void ui_main_oled_paint_static_labels(void)
{
	OLED_ShowString(0, 0, "Temp:", 16);
	OLED_ShowString(72, 0, "C", 16);
	OLED_ShowString(80, 0, "Max:", 16);

	OLED_ShowString(0, 16, "Mq2:", 16);
	OLED_ShowString(72, 16, "Th:", 16);

	OLED_ShowString(0, 32, "Mq5:", 16);
	OLED_ShowString(72, 32, "Th:", 16);

	OLED_ShowString(0, 48, "WF:", 16);
}

/* 阈值列：擦 Th: 起整段再画，避免三位数改两位时局部擦除留渣 */
static void main_oled_redraw_mq_th_row(u8 y_px, const char *th_num3)
{
	OLED_ClearGramSpan16(OLED_MAIN_X_MQ_TH_LABEL_X, OLED_MAIN_X_MQ_TH_STRIP_W, y_px);
	OLED_ShowString(OLED_MAIN_X_MQ_TH_LABEL_X, y_px, "Th:", 16);
	OLED_ShowString(OLED_MAIN_X_MQ2TH_V, y_px, th_num3, 16);
}

/* Sensor numeric columns into GRAM only (no panel refresh). Used after full GRAM clear. */
static void main_oled_paint_all_sensor_value_regions(void)
{
	char t3[8], ty2[8], m2v[16], m2t[8], m5v[16], m5t[8];

	if (!s_temp_ok)
		snprintf(t3, sizeof(t3), "%3s", "--");
	else
		snprintf(t3, sizeof(t3), "%3d", s_temp_c);
	snprintf(ty2, sizeof(ty2), "%2u", (unsigned)Temperature_yu);
	(void)snprintf(m2v, sizeof(m2v), "%05.2f", Smog_ppm);
	snprintf(m2t, sizeof(m2t), "%3u", (unsigned)Smog_yu);
	(void)snprintf(m5v, sizeof(m5v), "%05.2f", MQ5_ppm);
	snprintf(m5t, sizeof(m5t), "%3u", (unsigned)MQ5_yu);

	OLED_ClearGramSpan16(OLED_MAIN_X_TEMP_V, OLED_MAIN_X_TEMP_V_W, 0);
	OLED_ShowString(OLED_MAIN_X_TEMP_V, 0, t3, 16);
	OLED_ClearGramSpan16(OLED_MAIN_X_TEMPMAX_V, OLED_MAIN_X_TEMPMAX_W, 0);
	OLED_ShowString(OLED_MAIN_X_TEMPMAX_V, 0, ty2, 16);

	OLED_ClearGramSpan16(OLED_MAIN_X_MQ2_V, OLED_MAIN_X_MQ2_VAL_W, 16);
	OLED_ShowString(OLED_MAIN_X_MQ2_V, 16, m2v, 16);
	main_oled_redraw_mq_th_row(16, m2t);

	OLED_ClearGramSpan16(OLED_MAIN_X_MQ5_V, OLED_MAIN_X_MQ5_VAL_W, 32);
	OLED_ShowString(OLED_MAIN_X_MQ5_V, 32, m5v, 16);
	main_oled_redraw_mq_th_row(32, m5t);
}

static void main_oled_snap_value_caches_from_globals(void)
{
	last_temp_ok = (u8)s_temp_ok;
	last_temp = s_temp_c;
	last_temp_yu = Temperature_yu;
	last_mq2 = (int)(Smog_ppm * 100.0f + 0.5f);
	last_mq5 = (int)(MQ5_ppm * 100.0f + 0.5f);
	last_mq2_yu = Smog_yu;
	last_mq5_yu = MQ5_yu;
}

/*
 * Update only value columns that changed; call OLED_RefreshPages per 16px row band (0-1, 2-3, 4-5).
 * Expects str_smog / str_mq5 / str_*_yu already formatted for this frame.
 */
static void main_oled_sensor_values_to_gram_if_changed(void)
{
	char t3[8], ty2[8], m2v[16], m2t[8], m5v[16], m5t[8];
	int mq2_now = (int)(Smog_ppm * 100.0f + 0.5f);
	int mq5_now = (int)(MQ5_ppm * 100.0f + 0.5f);
	u8 row0 = 0, row1 = 0, row2 = 0;

	OLED_DisPlay_On();

	if (last_temp_ok != (u8)s_temp_ok || last_temp != s_temp_c) {
		if (!s_temp_ok)
			snprintf(t3, sizeof(t3), "%3s", "--");
		else
			snprintf(t3, sizeof(t3), "%3d", s_temp_c);
		OLED_ClearGramSpan16(OLED_MAIN_X_TEMP_V, OLED_MAIN_X_TEMP_V_W, 0);
		OLED_ShowString(OLED_MAIN_X_TEMP_V, 0, t3, 16);
		row0 = 1;
		last_temp_ok = (u8)s_temp_ok;
		last_temp = s_temp_c;
	}
	if (last_temp_yu != Temperature_yu) {
		snprintf(ty2, sizeof(ty2), "%2u", (unsigned)Temperature_yu);
		OLED_ClearGramSpan16(OLED_MAIN_X_TEMPMAX_V, OLED_MAIN_X_TEMPMAX_W, 0);
		OLED_ShowString(OLED_MAIN_X_TEMPMAX_V, 0, ty2, 16);
		row0 = 1;
		last_temp_yu = Temperature_yu;
	}
	if (row0 != 0u)
		OLED_RefreshPages(0, 1);

	if (last_mq2 != mq2_now) {
		(void)snprintf(m2v, sizeof(m2v), "%05.2f", Smog_ppm);
		OLED_ClearGramSpan16(OLED_MAIN_X_MQ2_V, OLED_MAIN_X_MQ2_VAL_W, 16);
		OLED_ShowString(OLED_MAIN_X_MQ2_V, 16, m2v, 16);
		row1 = 1;
		last_mq2 = mq2_now;
	}
	if (last_mq2_yu != Smog_yu) {
		snprintf(m2t, sizeof(m2t), "%3u", (unsigned)Smog_yu);
		main_oled_redraw_mq_th_row(16, m2t);
		row1 = 1;
		last_mq2_yu = Smog_yu;
	}
	if (row1 != 0u)
		OLED_RefreshPages(2, 3);

	if (last_mq5 != mq5_now) {
		(void)snprintf(m5v, sizeof(m5v), "%05.2f", MQ5_ppm);
		OLED_ClearGramSpan16(OLED_MAIN_X_MQ5_V, OLED_MAIN_X_MQ5_VAL_W, 32);
		OLED_ShowString(OLED_MAIN_X_MQ5_V, 32, m5v, 16);
		row2 = 1;
		last_mq5 = mq5_now;
	}
	if (last_mq5_yu != MQ5_yu) {
		snprintf(m5t, sizeof(m5t), "%3u", (unsigned)MQ5_yu);
		main_oled_redraw_mq_th_row(32, m5t);
		row2 = 1;
		last_mq5_yu = MQ5_yu;
	}
	if (row2 != 0u)
		OLED_RefreshPages(4, 5);
}

/* Line 4 from WiFi status onward (after "WF:"), GRAM only. Tail always shows RUN (no freeze). */
static void main_oled_line3_tail_to_gram(u8 edit_kind)
{
	char l0[22], l1[22], l2[22], l3[24];

	main_oled_fill_line_bufs(l0, sizeof(l0), l1, sizeof(l1), l2, sizeof(l2), l3, sizeof(l3), edit_kind);
	OLED_ClearGramSpan16(OLED_MAIN_X_WF_TAIL, 104u, 48);
	OLED_ShowString(OLED_MAIN_X_WF_TAIL, 48, &l3[3], 16);
}

/*
 * One-time (or after s4 / Chinese page) full GRAM rebuild: static labels + dynamic fields,
 * then a single OLED_Refresh. Does not redraw static labels during normal operation.
 */
static void ui_main_oled_sync_invalidate(u8 edit_kind)
{
	OLED_DisPlay_On();
	OLED_ClearGramBuffer();
	ui_main_oled_paint_static_labels();
	main_oled_paint_all_sensor_value_regions();
	main_oled_line3_tail_to_gram(edit_kind);
	OLED_Refresh();
	s_oled_main_has_screen = 1;
	main_oled_snap_value_caches_from_globals();
	s_prev_kind_line3 = (u8)edit_kind;
	s_prev_wifi_line3 = g_wifi_module_ok;
}

/* WiFi / PB12 mode digit on line 4: update tail only (pages 6..7). */
static void ui_main_oled_line3_quick(u8 edit_kind)
{
	u8 kind_ch;

	if (!s_oled_main_has_screen)
		return;
	kind_ch = ((u8)edit_kind != s_prev_kind_line3) ? 1u : 0u;
	if (kind_ch == 0u && g_wifi_module_ok == s_prev_wifi_line3)
		return;

	/*
	 * PB12 切换 M1/M2/M3 时仅刷新了第 4 行（pages 6–7）。Mq2/Mq5 两行仍走差分刷新：
	 * 若 last_mq* 已与当前读数一致，整轮不再 OLED_RefreshPages(2–5)，屏上第二/三行会
	 * 像「卡住」；此处使 MQ 缓存失效，随后 main_oled_sensor_values_to_gram_if_changed
	 * 会重推 Mq2/Mq5 数值与 Th。
	 */
	if (kind_ch != 0u) {
		last_mq2 = -1000;
		last_mq5 = -1000;
		last_mq2_yu = 0xFFu;
		last_mq5_yu = 0xFFu;
	}

	OLED_DisPlay_On();
	main_oled_line3_tail_to_gram(edit_kind);
	OLED_RefreshPages(6, 7);
	s_prev_kind_line3 = (u8)edit_kind;
	s_prev_wifi_line3 = g_wifi_module_ok;
}

/* Release level strictly below trip so hysteresis works even when trip <= ALARM_HYST_MQ. */
static float main_mq_alarm_clear_level(float trip)
{
	float r = trip - ALARM_HYST_MQ;

	if (r < 0.0f || r >= trip)
		r = trip * 0.5f;
	if (r < 0.0f)
		r = 0.0f;
	return r;
}

/*
 * 任一路锁存为 1：蜂鸣器 + PA8 + 继电器吸合。
 * 锁存清 0 且读数低于「阈值 − 滞回」后本函数关声光（MQ 与 main_alarm_update_latches 一致）。
 */
static void main_alarm_apply_outputs(void)
{
	if (s_alarm_latch_mq5 != 0u || s_alarm_latch_mq2 != 0u || s_alarm_latch_temp != 0u) {
		if (ALARM_BEEP_SLOW_PULSE != 0u) {
			if ((s_main_loop_count & 1u) != 0u) {
				BEEP_ON();
				LED_ON();
			} else {
				BEEP_OFF();
				LED_OFF();
			}
		} else {
			BEEP_ON();
			LED_ON();
		}
		RELAY_FAN_ON(); /* PA12 低：继电器吸合（报警全程保持，避免负载闪烁） */
	} else {
		BEEP_OFF();
		RELAY_FAN_OFF();
		if (!KEY_MODE_DOWN)
			LED_OFF();
	}
}

/*
 * 三路独立锁存（MQ5 / MQ2 / 温度），与屏上 Hi、C Max 对应。
 * 置位：MQ 为 round(ppm)>=阈；温度为 temp_ok 且 temp_c>=Temperature_yu。
 * 清除：MQ 为 round(ppm)<(阈−ALARM_HYST_MQ 的释放线，阈很小时用半阈)；温度为 temp_c<Max−ALARM_HYST_TEMP_C；
 *       DS18B20 失败则温度锁存强制清 0。全部锁存为 0 后 main_alarm_apply_outputs 关蜂鸣器/灯/继电器。
 */
static void main_alarm_update_latches(float mq5_ppm, float smog_ppm, int temp_c, u8 temp_ok)
{
	float trip5 = (float)MQ5_yu;
	float trip2 = (float)Smog_yu;
	float rel5;
	float rel2;
	/* 与 OLED 上 Th 一致：阈值为整数，触发用四舍五入后的读数比较，避免 199.6 vs 200 浮点边界不锁存 */
	int mq5_now_i = (int)(mq5_ppm + 0.5f);
	int mq2_now_i = (int)(smog_ppm + 0.5f);
	int mq5_trip_i = (int)MQ5_yu;
	int mq2_trip_i = (int)Smog_yu;
	u8 mq_may_set;
	u8 mq2_ok; /* 是否允许本帧「新置」MQ2 锁存（含预热满或明显超阈） */
	u8 mq5_ok;
	int trip_t = (int)Temperature_yu;

	if (trip5 < 1.0f)
		trip5 = 1.0f;
	if (trip2 < 1.0f)
		trip2 = 1.0f;
	rel5 = main_mq_alarm_clear_level(trip5);
	rel2 = main_mq_alarm_clear_level(trip2);

	/* N=0：上电即允许 MQ 新报警；N>0：满 N 轮后才允许。N 过大（常见误配 90）按 0 处理 */
	{
		u32 arm_n = (u32)ALARM_MQ_ARM_LOOPS;

		if (arm_n > (u32)ALARM_MQ_ARM_LOOPS_PUBLISH_CAP)
			arm_n = 0u;
		mq_may_set = (arm_n == 0u || s_main_loop_count >= arm_n) ? 1u : 0u;
	}
	/* 预热未满但读数已明显高于阈（≥125%），仍允许 MQ 新报警，避免「超阈很久不响」 */
	mq5_ok = mq_may_set;
	if (mq5_ok == 0u && (mq5_now_i >= mq5_trip_i || mq5_ppm >= trip5) && mq5_ppm >= trip5 * 1.25f)
		mq5_ok = 1u;
	mq2_ok = mq_may_set;
	if (mq2_ok == 0u && (mq2_now_i >= mq2_trip_i || smog_ppm >= trip2) && smog_ppm >= trip2 * 1.25f)
		mq2_ok = 1u;

	if (s_alarm_latch_mq5 == 0u) {
		if (mq5_ok != 0u && (mq5_now_i >= mq5_trip_i || mq5_ppm >= trip5))
			s_alarm_latch_mq5 = 1u;
	} else {
		if (mq5_now_i < (int)(rel5 + 0.5f))
			s_alarm_latch_mq5 = 0u;
	}

	if (s_alarm_latch_mq2 == 0u) {
		if (mq2_ok != 0u && (mq2_now_i >= mq2_trip_i || smog_ppm >= trip2))
			s_alarm_latch_mq2 = 1u;
	} else {
		if (mq2_now_i < (int)(rel2 + 0.5f))
			s_alarm_latch_mq2 = 0u;
	}

	if (trip_t < 1)
		trip_t = 1;
	if (temp_ok == 0u) {
		s_alarm_latch_temp = 0u;
	} else if (s_alarm_latch_temp == 0u) {
		if (temp_c >= trip_t)
			s_alarm_latch_temp = 1u;
	} else {
		int rel_t = trip_t - (int)ALARM_HYST_TEMP_C;

		if (rel_t < 1)
			rel_t = 1;
		if (temp_c < rel_t)
			s_alarm_latch_temp = 0u;
	}
}

/*
 * Air quality bucket 1=good 2=medium 3=poor for s4() and quality.
 * Buzzer uses main_alarm_update_latches() (hysteresis), not these instant comparisons alone.
 */
static void kitchen_air_quality(float mq5_ppm, float smog_ppm, int temp_c, u8 temp_ok, u8 *out_q)
{
	float mq5_lo = (float)MQ5_yu * 0.5f;
	float sm_lo = (float)Smog_yu * 0.5f;
	int t_hi = (Temperature_yu > 5) ? (int)Temperature_yu - 5 : (int)Temperature_yu;

	if (!temp_ok) {
		if (mq5_ppm < mq5_lo && smog_ppm < sm_lo)
			*out_q = 1;
		else if (mq5_ppm >= (float)MQ5_yu || smog_ppm >= (float)Smog_yu)
			*out_q = 3;
		else
			*out_q = 2;
		return;
	}

	if (mq5_ppm < mq5_lo && smog_ppm < sm_lo && temp_c < t_hi)
		*out_q = 1;
	else if (mq5_ppm >= (float)MQ5_yu || smog_ppm >= (float)Smog_yu || temp_c >= (int)Temperature_yu)
		*out_q = 3;
	else
		*out_q = 2;
}

/* Called once at boot: limits live in RAM only, so every NVIC/reset re-runs main() and this. */
static void main_alarm_thresholds_reset_defaults(void)
{
	Temperature_yu = (u8)DEFAULT_TEMPERATURE_YU;
	Smog_yu = (u8)DEFAULT_SMOG_YU;
	MQ5_yu = (u8)DEFAULT_MQ5_YU;
	kind = 1;
}

/*
 * ============================================================================
 * main() -- kitchen environment monitor entry point
 * ----------------------------------------------------------------------------
 * BOOT SEQUENCE (order matters):
 *   A) Default alarm thresholds, NVIC, SysTick via delay_init(), board GPIO.
 *   B) Power-on beep for POWER_ON_BEEP_MS (MCU alive cue).
 *   C) OLED init + self-test (early proof the display path works).
 *   D) MQ2/MQ5 ADC init after OLED (stable bring-up order).
 *   E) USART1 + ESP8266 setup (long); OLED shows "WiFi setup" then "RUN".
 * ----------------------------------------------------------------------------
 * MAIN LOOP while(1). Numbered blocks (1)-(7) in source follow:
 *   (1) MQ2/MQ5 ADC，阈值键（PB0+/PB1-/PB12），再 DS18B20 PA3
 *   (2) format OLED/WiFi strings（str_*_yu 等）
 *   (3) result[] + str；报警锁存与蜂鸣器/灯/继电器（须在 WiFi 之前，避免 sta_boot 长时间阻塞）
 *   (3c) wifi_cloud_periodic / wifi_http_poll（可阻塞较久）
 *   (5) Main OLED: sync once then value columns only on data change (per-row RefreshPages) + hold
 *   (6) PB13 s4() info page (Chinese), then restore main UI
 *   (7) memset(str); OLED_DisPlay_On
 * ----------------------------------------------------------------------------
 * Smog_* / Smog_GetPPM() are MQ-2 on PA0 ADC; OLED label is "MQ2:".
 * All comments in main() are ASCII for Keil/GBK toolchains; see README for wiring.
 * ============================================================================
 */
int main(void)
{
	/* ---------- Local variables (used every loop iteration) ----------
	 * tmeas       : scratch for ds18b20_read_temp_c (integer deg C).
	 * Smog_ppm / MQ5_ppm : file-static; set each loop from Smog_GetPPM / MQ5_GetPPM.
	 * i           : loop index when formatting str from result[].
	 */
	signed char tmeas = 25;
	int i = 0;

	/* ---------- Default alarm thresholds (see DEFAULT_*; reset every MCU power-on/reset) ----------
	 * Temperature_yu : max temp (C); buzzer when reading >= limit; also used
	 *                    in kitchen_air_quality().
	 * Smog_yu / MQ5_yu : vs scaled MQ2/MQ5 on OLED (not legal metrology ppm).
	 * str_shidu      : no humidity sensor; keep "--" for protocol placeholder.
	 */
	main_alarm_thresholds_reset_defaults();
	strcpy(str_shidu, "--");

	/* ---------- SysTick timing: MUST run before OLED, DS18B20, 1-Wire bit timing ----------
	 * delay_init() sets fac_us/fac_ms used by delay_ms() and delay_us().
	 */
	NVIC_Configuration();
	delay_init();

	/* ---------- Board GPIO: keys / LED / buzzer / relay IN — board.c + board.h ---------- */
	board_init();

	/* ---------- Power-on beep: duration = macro POWER_ON_BEEP_MS (top of main.c) ---------- */
	BEEP_ON();
#if POWER_ON_BEEP_MS > 0
	delay_ms((u16)POWER_ON_BEEP_MS);
#endif
	BEEP_OFF();

	/* ---------- OLED SSD1306, bit-bang I2C PB6=SCL PB7=SDA ---------- */
	OLED_Init();
	/*
	 * OLED_SelfTest_Visual():
	 *   - Full bright at two common slave addresses (0x3C / 0x3D class modules).
	 *   - Then text to prove write path.
	 *   - After return, PA8 blinks 3x so you know CPU reached here even if panel dead.
	 * If I2C probe got ACK (g_oled_i2c_ack_ok), extra 3s beep (ACK != pixels OK).
	 */
	OLED_SelfTest_Visual();
	if (g_oled_i2c_ack_ok) {
		BEEP_ON();
		delay_ms(3000);
		BEEP_OFF();
	}
	/* PA8: three blink pairs = self-test stage finished */
	{
		u8 bi;
		for (bi = 0; bi < 3u; bi++) {
			LED_ON();
			delay_ms(120);
			LED_OFF();
			delay_ms(120);
		}
	}

	/* ---------- MQ-2 / MQ-5 ADC on PA0/PA1; pins do not clash with OLED PB6/PB7 ---------- */
	MQ2_Init();
	MQ5_Init();

	/* ---------- USART1 115200 to ESP8266 (PA9 TX, PA10 RX) ---------- */
	UART1_Config();

	/*
	 * WiFi: atk_8266_start_trans() runs long AT sequences; blank OLED for tens of
	 * seconds looks like a dead board, so:
	 *   - Show "WiFi setup" while configuring.
	 *   - After success, show "RUN" then delay_ms(2000) for a readable hand-off.
	 */
	OLED_DisPlay_On();
	OLED_Clear();
	OLED_ShowString(0, 20, "WiFi setup", 16);
	OLED_Refresh();
	atk_8266_start_trans();
	OLED_Clear();
	OLED_ShowString(0, 24, "RUN", 16);
	OLED_Refresh();

	delay_ms(2000);

	/* Baseline key levels so we do not beep once at loop entry for keys held at boot. */
	s_keys_prev = key_bits_now();

	/* ========================================================================
	 * Super loop: sample, UI, WiFi (四键：无 OLED 冻结).
	 * ======================================================================== */
	while (1) {
		s_main_loop_count++;
		poll_keys_ack_beep();

		/*
		 * 先读 MQ 再立刻扫阈值键，最后做 DS18B20（~800ms）。原先先温度再 MQ 再按键，
		 * 长延时期间松手会导致 Yuzhi_kind_change 漏检，OLED 上 Th/Max 看似调不动。
		 */
		Smog_ppm = Smog_GetPPM();
		MQ5_ppm = MQ5_GetPPM();

		strcpy(str_shidu, "--");
		if (s_temp_ok)
			sprintf(str_temp, "%d", s_temp_c);
		else
			strcpy(str_temp, "--");
		snprintf(str_smog, sizeof(str_smog), "%05.2f", Smog_ppm);
		snprintf(str_mq5, sizeof(str_mq5), "%05.2f", MQ5_ppm);

		/* ----- (1b) Threshold UI：紧接 MQ 短采样后扫键，避免 DS18B20 的 ~800ms 内松手漏检 ----- */
		{
			u8 y0t = Temperature_yu, y0s = Smog_yu, y05 = MQ5_yu;

			Yuzhi_kind_change(&kind, &Temperature_yu, &Smog_yu, &MQ5_yu);
			if (s_oled_main_has_screen != 0u &&
			    (Temperature_yu != y0t || Smog_yu != y0s || MQ5_yu != y05)) {
				main_oled_paint_all_sensor_value_regions();
				OLED_RefreshPages(0, 5);
				main_oled_snap_value_caches_from_globals();
			}
		}

		/*
		 * MQ 数值 OLED：在 DS18 / WiFi 之前刷新。原先只在轮末刷新，整轮里 MQ 已更新但屏要等
		 * ~800ms + WiFi + OLED_PAGE_HOLD，易被误判为「到阈值后读数不变」；此处差分更新与轮末相同。
		 */
		if (s_oled_main_has_screen != 0u)
			main_oled_sensor_values_to_gram_if_changed();

		/* ----- (1c) DS18B20（PA3 1-Wire，内部约 800ms）----- */
		if (ds18b20_read_temp_c(&tmeas) == 0) {
			s_temp_c = (int)tmeas;
			s_temp_ok = 1;
		} else {
			/* Read failed: OLED/WiFi show "--"; alarm latch clears in main_alarm_update_latches */
			s_temp_ok = 0;
			tmeas = (signed char)s_temp_c;
		}
		if (s_temp_ok)
			sprintf(str_temp, "%d", s_temp_c);
		else
			strcpy(str_temp, "--");

		sprintf(str_temp_yu, "%d", Temperature_yu);
		sprintf(str_smog_yu, "%d", Smog_yu);
		sprintf(str_mq5_yu, "%d", MQ5_yu);
		kitchen_air_quality(MQ5_ppm, Smog_ppm, s_temp_c, s_temp_ok, &quality);

		/* Line 4 tail when PB12 or WiFi changes. */
		ui_main_oled_line3_quick(kind);

		/* ----- (3) WiFi payload result[] and str (must match OLED numbers; finalize before TX) -----
		 * result[0] fixed 0 (humidity slot); [1..6] temp, MQ2, MQ5 ints + three limits.
		 * str: space-separated decimals; tail strncat adds host padding zeros.
		 */
		result[0] = 0;
		result[1] = s_temp_c;
		result[2] = (int)Smog_ppm;
		result[3] = (int)MQ5_ppm;
		result[4] = Temperature_yu;
		result[5] = Smog_yu;
		result[6] = MQ5_yu;
		{
			int n = snprintf(str, sizeof(str), "%d", result[0]);
			for (i = 1; i < 7 && n > 0 && (size_t)n < sizeof(str); i++)
				n += snprintf(str + n, sizeof(str) - (size_t)n, " %d", result[i]);
		}
		if (strlen(str) + 1 < sizeof(str))
			strncat(str, " 0 0 0 0 0 0 0 0 0 0 0 0 0 0", sizeof(str) - strlen(str) - 1);

		/*
		 * (3b) 报警须在 WiFi 之前：wifi_cloud_periodic 里可能长时间 wifi_cloud_sta_boot（RST+CWJAP），
		 * 若报警写在 WiFi 后面，整轮主循环卡死时蜂鸣器/LED 永远不执行。
		 */
		main_alarm_update_latches(MQ5_ppm, Smog_ppm, s_temp_c, s_temp_ok);
		main_alarm_apply_outputs();

		/* ----- (3c) WiFi: SoftAP HTTP page, or STA TCP cloud upload（可阻塞较久）----- */
#if WIFI_CLOUD_STA
		wifi_cloud_periodic(s_temp_c, s_temp_ok, Smog_ppm, MQ5_ppm, Temperature_yu, Smog_yu, MQ5_yu);
#else
		wifi_http_poll(str_temp, str_smog, str_mq5, s_temp_ok);
#endif
		main_alarm_apply_outputs(); /* WiFi 久等后重申 GPIO；s4 内曾 LED_OFF 也需拉回 */

		/* ----- (5) Main OLED: sync once, then value columns only when data changes (per-row RefreshPages). */
		if (!s_oled_main_has_screen)
			ui_main_oled_sync_invalidate(kind);
		else
			main_oled_sensor_values_to_gram_if_changed();
#if OLED_PAGE_HOLD_MS > 0
		hold_ms_with_key_poll((u16)OLED_PAGE_HOLD_MS);
#endif
		main_alarm_apply_outputs();

		/* ----- (6) PB13 s4(): Chinese full-screen, then sync_invalidate (static+values, one Refresh) ----- */
		s4(kind, str_shidu, str_temp, str_smog, str_mq5, str_temp_yu, str_smog_yu, str_mq5_yu, quality);
		main_alarm_apply_outputs();

		memset(str, 0, sizeof(str));
		/*
		 * Wake display path after WiFi (long gaps without OLED traffic).
		 * Low-cost three-byte command burst; avoids panel staying off on marginal clones.
		 */
		OLED_DisPlay_On();
	}

	return 0;
}
