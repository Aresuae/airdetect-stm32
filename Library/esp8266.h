#ifndef _ESP8266_H
#define _ESP8266_H

#include "sys.h"
#include "delay.h"
#include "uart.h"
#include "string.h"
#include <stdio.h>

/* atk_8266_start_trans 末尾更新：1=AT 与上云（默认 TCP）就绪，0=模块未就绪或指令失败 */
extern volatile u8 g_wifi_module_ok;

u8 atk_8266_send_cmd(char *cmd, char *ack, u16 waittime);
u8 *atk_8266_send_data(char *cmd, u16 waittime);
u8 atk_8266_check_cmd(char *str);
void atk_8266_start_trans(void);
u8 atk_8266_quit_trans(void);
/* Raw TCP payload on CIPMUX link (after AT+CIPSEND prompt). len <= 450. */
u8 atk_8266_tcp_send(u8 link_id, const char *data, u16 len);
/* CIPMUX=0: AT+CIPSEND=<len> then payload; len <= 2048 (ESP 限制，此处与 tcp_send 一致用 450). */
u8 atk_8266_tcp_send0(const char *data, u16 len);

#endif
