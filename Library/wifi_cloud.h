#ifndef WIFI_CLOUD_H
#define WIFI_CLOUD_H

#include "sys.h"

/*
 * WiFi 上云模式（默认开启）
 *   1：ESP8266 做 STA，CWJAP 后 **TCP** 连 **`WIFI_CLOUD_TCP_HOST:WIFI_CLOUD_TCP_PORT`**（默认 bemfa.com:8344），
 *      **`AT+CIPSEND`** 发巴法 **`cmd=1`/`cmd=2`**；无 SoftAP。
 *   0：SoftAP + 本地 HTTP（wifi_http.c）。
 *
 * 私钥填 **`WIFI_BEMFA_UID`**；空则走自建 **`主题&msg=…`** 文本行（仍经同一 TCP 连接）。
 *
 * **MQTT**（`AT+MQTT*`）备选实现放在 **`wifi_cloud.c` 内 `#if 0`**；改回 MQTT 需打开该段并改 `cloud_session_start` / 周期上报逻辑。
 */
#ifndef WIFI_CLOUD_STA
#define WIFI_CLOUD_STA 1
#endif

/*
 * 路由器或手机热点（须 2.4GHz；SSID/密码与手机「个人热点」里一字不差，区分大小写）。
 */
#ifndef WIFI_STA_SSID
#define WIFI_STA_SSID "我不爱学习"
#endif
#ifndef WIFI_STA_PASS
#define WIFI_STA_PASS "syx123456"
#endif

#ifndef WIFI_CWJAP_WAIT_UNITS
#define WIFI_CWJAP_WAIT_UNITS 600u
#endif
#ifndef WIFI_CWJAP_RETRIES
#define WIFI_CWJAP_RETRIES 3u
#endif

#ifndef WIFI_CWJAP_BOOT_WAIT_UNITS
#define WIFI_CWJAP_BOOT_WAIT_UNITS 120u
#endif
#ifndef WIFI_CWJAP_BOOT_RETRIES
#define WIFI_CWJAP_BOOT_RETRIES 1u
#endif

/* 巴法 TCP 设备云 */
#ifndef WIFI_CLOUD_TCP_HOST
#define WIFI_CLOUD_TCP_HOST "bemfa.com"
#endif
#ifndef WIFI_CLOUD_TCP_PORT
#define WIFI_CLOUD_TCP_PORT 8344u
#endif

/* 以下为 MQTT 备选（`wifi_cloud.c` 中 #if 0 块编译时用） */
#ifndef WIFI_CLOUD_MQTT_HOST
#define WIFI_CLOUD_MQTT_HOST "bemfa.com"
#endif
/* 课程/平台常要求 TLS 8883；巴法文档 TLS 为 9503、明文 9501，按实际可改 */
#ifndef WIFI_CLOUD_MQTT_PORT
#define WIFI_CLOUD_MQTT_PORT 8883u
#endif
/*
 * ESP8266 AT+MQTTUSERCFG 第二参数：1=明文 TCP，2=TLS 不校验证书（需模组支持）。
 * 与 WIFI_CLOUD_MQTT_PORT 搭配：8883/9503 通常配 2；9501 配 1。
 */
#ifndef WIFI_CLOUD_MQTT_SCHEME
#define WIFI_CLOUD_MQTT_SCHEME 2u
#endif

#ifndef WIFI_CLOUD_TOPIC_STR
#define WIFI_CLOUD_TOPIC_STR "esp8266"
#endif
/*
 * 上报主题 = 根 + 后缀；巴法习惯用 …/up 表示只更新云端数据。
 * 再发一条根主题由 WIFI_BEMFA_CMD2_PUBLISH_ROOT_ALSO 控制。
 */
#ifndef WIFI_BEMFA_CMD2_TOPIC_SUFFIX
#define WIFI_BEMFA_CMD2_TOPIC_SUFFIX "/up"
#endif
#ifndef WIFI_BEMFA_CMD2_PUBLISH_ROOT_ALSO
#define WIFI_BEMFA_CMD2_PUBLISH_ROOT_ALSO 1u
#endif

/*
 * 巴法控制台「私钥」；TCP 下用于 **cmd=1/cmd=2** 的 **uid=**；留空则不发巴法行，仅发自建 **`主题&msg=…`**。
 *
 * 控制台请建 **TCP 设备云** 主题，名称与 **`WIFI_CLOUD_TOPIC_STR`** 一致。
 */
#ifndef WIFI_BEMFA_UID
#define WIFI_BEMFA_UID "2010ab743cc3487796e8ca3939042acb"
#endif

#ifndef WIFI_CLOUD_UPLOAD_LOOPS
#define WIFI_CLOUD_UPLOAD_LOOPS 3u
#endif

#define WIFI_CLOUD_PAYLOAD_MAX 256u

void wifi_cloud_sta_boot(void);
void wifi_cloud_periodic(int temp_c, u8 temp_ok, float mq2_ppm, float mq5_ppm,
    u8 temp_yu, u8 mq2_yu, u8 mq5_yu);

#endif
