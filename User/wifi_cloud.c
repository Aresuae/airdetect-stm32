#include "wifi_cloud.h"
#include "esp8266.h"
#include "uart.h"
#include "delay.h"
#include <stdio.h>
#include <string.h>

extern volatile u8 g_wifi_module_ok;

#if WIFI_CLOUD_STA

static u8 s_tcp_ready;
static u8 s_cwjap_use_boot_profile = 1u;

static u8 cloud_tcp_connect(void)
{
	char buf[96];

	s_tcp_ready = 0u;
	(void)atk_8266_send_cmd("AT+CIPCLOSE", "OK", 30);
	delay_ms(150);
	snprintf(buf, sizeof(buf), "AT+CIPSTART=\"TCP\",\"%s\",%u", WIFI_CLOUD_TCP_HOST,
	    (unsigned)WIFI_CLOUD_TCP_PORT);
	if (atk_8266_send_cmd(buf, "OK", 120) != 0u)
		return 1u;
	delay_ms(400);
	return 0u;
}

/* 巴法 TCP：连上后须订阅，设备才显示在线；见 https://cloud.bemfa.com/docs/src/tcp.html */
static u8 bemfa_subscribe_once(void)
{
	char buf[WIFI_CLOUD_PAYLOAD_MAX];

	if (WIFI_BEMFA_UID[0] == '\0')
		return 0u;
	if (WIFI_BEMFA_CMD2_TOPIC_SUFFIX[0] != '\0') {
		(void)snprintf(buf, sizeof(buf), "cmd=1&uid=%s&topic=%s,%s%s\r\n",
		    WIFI_BEMFA_UID, WIFI_CLOUD_TOPIC_STR, WIFI_CLOUD_TOPIC_STR,
		    WIFI_BEMFA_CMD2_TOPIC_SUFFIX);
	} else {
		(void)snprintf(buf, sizeof(buf), "cmd=1&uid=%s&topic=%s\r\n", WIFI_BEMFA_UID,
		    WIFI_CLOUD_TOPIC_STR);
	}
	return atk_8266_tcp_send0(buf, (u16)strlen(buf));
}

static u8 cloud_session_start(void)
{
	if (cloud_tcp_connect() != 0u)
		return 1u;
	if (WIFI_BEMFA_UID[0] != '\0') {
		if (bemfa_subscribe_once() != 0u)
			return 1u;
		delay_ms(120);
	}
	s_tcp_ready = 1u;
	return 0u;
}

/* 发一条 cmd=2 或自建行；失败则关链并重连会话，最多 3 次。返回 0=成功 */
static u8 bemfa_tcp_send_line_with_recovery(const char *line, u16 plen)
{
	u8 attempt;

	if (line == NULL || plen == 0u || plen > 450u)
		return 1u;
	for (attempt = 0u; attempt < 3u; attempt++) {
		if (atk_8266_tcp_send0(line, plen) == 0u) {
			delay_ms(120);
			uart1_rx_clear();
			return 0u;
		}
		(void)atk_8266_send_cmd("AT+CIPCLOSE", "OK", 30);
		delay_ms(200);
		s_tcp_ready = 0u;
		if (cloud_session_start() != 0u)
			break;
	}
	return 1u;
}

/*
 * ---------- 备选：巴法 MQTT（AT+MQTT*），默认不编译；改 #if 0 为 #if 1 后还须把上面
 * cloud_session_start / bemfa_tcp_send_line_with_recovery 与 periodic 改回调 MQTT ----------
 */
#if 0
static u8 s_mqtt_ready;
static u8 mqtt_wait_connected(u16 max_100ms)
{
	u16 u;

	for (u = 0u; u < max_100ms; u++) {
		delay_ms(100);
		if (uart1_rx_ring_contains("+MQTTCONNECTED") != 0u)
			return 0u;
		if (uart1_rx_ring_contains("ERROR") != 0u)
			return 1u;
	}
	return 1u;
}

static void mqtt_session_clean(void)
{
	uart1_rx_clear();
	u1_printf("AT+MQTTCLEAN=0\r\n");
	delay_ms(500);
	uart1_rx_clear();
}

static u8 cloud_mqtt_setup(void)
{
	char buf[WIFI_CLOUD_PAYLOAD_MAX];

	s_mqtt_ready = 0u;
	if (WIFI_BEMFA_UID[0] == '\0')
		return 1u;
	mqtt_session_clean();
	(void)snprintf(buf, sizeof(buf), "AT+MQTTUSERCFG=0,%u,\"%s\",\"\",\"\",0,0,\"\"",
	    (unsigned)WIFI_CLOUD_MQTT_SCHEME, WIFI_BEMFA_UID);
	if (atk_8266_send_cmd(buf, "OK", 100u) != 0u)
		return 1u;
	uart1_rx_clear();
	(void)snprintf(buf, sizeof(buf), "AT+MQTTCONN=0,\"%s\",%u,1", WIFI_CLOUD_MQTT_HOST,
	    (unsigned)WIFI_CLOUD_MQTT_PORT);
	u1_printf("%s\r\n", buf);
	if (mqtt_wait_connected(120u) != 0u) {
		uart1_rx_clear();
		return 1u;
	}
	uart1_rx_clear();
	(void)snprintf(buf, sizeof(buf), "AT+MQTTSUB=0,\"%s\",0", WIFI_CLOUD_TOPIC_STR);
	if (atk_8266_send_cmd(buf, "OK", 100u) != 0u)
		return 1u;
	if (WIFI_BEMFA_CMD2_TOPIC_SUFFIX[0] != '\0') {
		char tfull[80];

		(void)snprintf(tfull, sizeof(tfull), "%s%s", WIFI_CLOUD_TOPIC_STR,
		    WIFI_BEMFA_CMD2_TOPIC_SUFFIX);
		(void)snprintf(buf, sizeof(buf), "AT+MQTTSUB=0,\"%s\",0", tfull);
		if (atk_8266_send_cmd(buf, "OK", 100u) != 0u)
			return 1u;
	}
	s_mqtt_ready = 1u;
	return 0u;
}

static u8 bemfa_mqtt_publish_with_recovery(const char *topic, const char *msg)
{
	char buf[WIFI_CLOUD_PAYLOAD_MAX];
	u8 attempt;
	size_t tl;
	size_t ml;

	if (topic == NULL || msg == NULL)
		return 1u;
	tl = strlen(topic);
	ml = strlen(msg);
	if (tl + ml + 40u > sizeof(buf))
		return 1u;
	for (attempt = 0u; attempt < 3u; attempt++) {
		(void)snprintf(buf, sizeof(buf), "AT+MQTTPUB=0,\"%s\",\"%s\",0,0", topic, msg);
		if (atk_8266_send_cmd(buf, "OK", 120u) == 0u)
			return 0u;
		mqtt_session_clean();
		delay_ms(400);
		s_mqtt_ready = 0u;
		if (cloud_mqtt_setup() != 0u)
			break;
	}
	return 1u;
}
#endif /* MQTT 备选结束 */

static u8 wifi_run_cwjap_line(char *line, u16 wait_units)
{
	u16 u;

	uart1_rx_clear();
	u1_printf("%s\r\n", line);
	for (u = wait_units; u > 0u; u--) {
		delay_ms(100);
		if (uart1_rx_ring_contains("WIFI GOT IP")) {
			uart1_rx_clear();
			return 0u;
		}
		if (uart1_rx_ring_contains("ERROR")) {
			uart1_rx_clear();
			return 1u;
		}
		if (uart1_rx_ring_contains("+CWJAP:1") || uart1_rx_ring_contains("+CWJAP:2") ||
		    uart1_rx_ring_contains("+CWJAP:3") || uart1_rx_ring_contains("+CWJAP:4") ||
		    uart1_rx_ring_contains("+CWJAP:5") || uart1_rx_ring_contains("FAIL")) {
			uart1_rx_clear();
			return 1u;
		}
		if (uart1_rx_ring_contains("OK")) {
			uart1_rx_clear();
			return 0u;
		}
		if (uart1_rx_ring_contains("busy")) {
			delay_ms(400);
		}
	}
	uart1_rx_clear();
	return 1u;
}

static u8 wifi_station_join_ap(u16 wait_u, u8 retries)
{
	char wjap[192];
	u32 tryn;

	if (WIFI_STA_SSID[0] == '\0' || WIFI_STA_PASS[0] == '\0')
		return 1u;
	if (strncmp(WIFI_STA_SSID, "YOUR_", 5) == 0)
		return 1u;

	for (tryn = 0u; tryn < (u32)retries; tryn++) {
		if (tryn > 0u) {
			(void)atk_8266_send_cmd("AT+CWQAP", "OK", 40);
			delay_ms(800);
		}
		(void)snprintf(wjap, sizeof(wjap), "AT+CWJAP=\"%s\",\"%s\"", WIFI_STA_SSID,
		    WIFI_STA_PASS);
		if (wifi_run_cwjap_line(wjap, wait_u) == 0u)
			return 0u;
		(void)snprintf(wjap, sizeof(wjap), "AT+CWJAP_CUR=\"%s\",\"%s\"", WIFI_STA_SSID,
		    WIFI_STA_PASS);
		if (wifi_run_cwjap_line(wjap, wait_u) == 0u)
			return 0u;
		(void)snprintf(wjap, sizeof(wjap), "AT+CWJAP_DEF=\"%s\",\"%s\"", WIFI_STA_SSID,
		    WIFI_STA_PASS);
		if (wifi_run_cwjap_line(wjap, wait_u) == 0u)
			return 0u;
		delay_ms(2000);
	}
	return 1u;
}

void wifi_cloud_sta_boot(void)
{
	int i;
	u16 wu;
	u8 rt;

	g_wifi_module_ok = 0u;
	s_tcp_ready = 0u;
	wu = s_cwjap_use_boot_profile ? (u16)WIFI_CWJAP_BOOT_WAIT_UNITS : (u16)WIFI_CWJAP_WAIT_UNITS;
	rt = s_cwjap_use_boot_profile ? (u8)WIFI_CWJAP_BOOT_RETRIES : (u8)WIFI_CWJAP_RETRIES;

	delay_ms(500);
	for (i = 0; i < 15; i++) {
		if (atk_8266_send_cmd("AT", "OK", 30) == 0u)
			break;
		delay_ms(200);
	}
	(void)atk_8266_send_cmd("ATE0", "OK", 30);
	delay_ms(100);

	uart1_rx_clear();
	u1_printf("AT+RST\r\n");
	delay_ms(2600);
	uart1_rx_clear();
	for (i = 0; i < 12; i++) {
		if (atk_8266_send_cmd("AT", "OK", 40) == 0u)
			break;
		delay_ms(200);
	}
	(void)atk_8266_send_cmd("ATE0", "OK", 30);
	delay_ms(100);

	(void)atk_8266_send_cmd("AT+CWMODE=1", "OK", 100);
	delay_ms(300);

	if (wifi_station_join_ap(wu, rt) != 0u)
		goto out;
	delay_ms(500);

	if (atk_8266_send_cmd("AT+CIPMUX=0", "OK", 60) != 0u)
		goto out;

	if (cloud_session_start() != 0u)
		goto out;

	g_wifi_module_ok = 1u;
out:
	s_cwjap_use_boot_profile = 0u;
}

void wifi_cloud_periodic(int temp_c, u8 temp_ok, float mq2_ppm, float mq5_ppm,
    u8 temp_yu, u8 mq2_yu, u8 mq5_yu)
{
	static u8 s_loop_div;
	static u8 s_full_retry_gate;
	char payload[WIFI_CLOUD_PAYLOAD_MAX];
	char topic_pub[80];
	char msgb[56];
	u16 plen;
	int tval;
	int m2i;
	int m5i;

	if (g_wifi_module_ok == 0u) {
		s_full_retry_gate++;
		if (s_full_retry_gate < 5u)
			return;
		s_full_retry_gate = 0u;
		wifi_cloud_sta_boot();
		return;
	}
	s_full_retry_gate = 0u;

	if (s_tcp_ready == 0u) {
		if (cloud_session_start() != 0u)
			g_wifi_module_ok = 0u;
		return;
	}

	s_loop_div++;
	if (s_loop_div < WIFI_CLOUD_UPLOAD_LOOPS)
		return;
	s_loop_div = 0u;

	tval = (temp_ok != 0u) ? temp_c : 0;
	m2i = (int)(mq2_ppm * 100.0f + 0.5f);
	m5i = (int)(mq5_ppm * 100.0f + 0.5f);

	if (WIFI_BEMFA_UID[0] != '\0') {
		(void)snprintf(msgb, sizeof(msgb), "%d,%d,%d,%d,%d,%d", tval, (int)temp_yu, m2i,
		    (int)mq2_yu, m5i, (int)mq5_yu);
		(void)snprintf(topic_pub, sizeof(topic_pub), "%s%s", WIFI_CLOUD_TOPIC_STR,
		    WIFI_BEMFA_CMD2_TOPIC_SUFFIX);
		(void)snprintf(payload, sizeof(payload), "cmd=2&uid=%s&topic=%s&msg=%s\r\n",
		    WIFI_BEMFA_UID, topic_pub, msgb);
		plen = (u16)strlen(payload);
		if (bemfa_tcp_send_line_with_recovery(payload, plen) != 0u) {
			g_wifi_module_ok = 0u;
			s_tcp_ready = 0u;
			return;
		}
		if (WIFI_BEMFA_CMD2_TOPIC_SUFFIX[0] != '\0' &&
		    WIFI_BEMFA_CMD2_PUBLISH_ROOT_ALSO != 0u) {
			delay_ms(150);
			(void)snprintf(payload, sizeof(payload), "cmd=2&uid=%s&topic=%s&msg=%s\r\n",
			    WIFI_BEMFA_UID, WIFI_CLOUD_TOPIC_STR, msgb);
			plen = (u16)strlen(payload);
			if (bemfa_tcp_send_line_with_recovery(payload, plen) != 0u) {
				g_wifi_module_ok = 0u;
				s_tcp_ready = 0u;
			}
		}
	} else {
		(void)snprintf(payload, sizeof(payload), "%s&msg=%d,%d,%d,%d,%d,%d",
		    WIFI_CLOUD_TOPIC_STR, tval, (int)temp_yu, m2i, (int)mq2_yu, m5i, (int)mq5_yu);
		plen = (u16)strlen(payload);
		if (plen == 0u || plen > 450u)
			return;
		if (bemfa_tcp_send_line_with_recovery(payload, plen) != 0u) {
			g_wifi_module_ok = 0u;
			s_tcp_ready = 0u;
		}
	}
}

#else /* !WIFI_CLOUD_STA */

void wifi_cloud_sta_boot(void)
{
}

void wifi_cloud_periodic(int temp_c, u8 temp_ok, float mq2_ppm, float mq5_ppm,
    u8 temp_yu, u8 mq2_yu, u8 mq5_yu)
{
	(void)temp_c;
	(void)temp_ok;
	(void)mq2_ppm;
	(void)mq5_ppm;
	(void)temp_yu;
	(void)mq2_yu;
	(void)mq5_yu;
}

#endif /* WIFI_CLOUD_STA */
