#include "wifi_http.h"
#include "esp8266.h"
#include "uart.h"
#include <stdio.h>
#include <string.h>

void wifi_http_poll(const char *temp_disp, const char *mq2_disp, const char *mq5_disp, u8 temp_valid)
{
	char chunk[768];
	char *p, *colon, *body, *q;
	u16 na;
	int lid, paylen;
	u16 off, total;
	char rsp[512];
	char close_cmd[24];
	const char *tv;

	if (uart1_rx_ring_avail() < 10u)
		return;
	na = uart1_rx_ring_peek_copy((u8 *)chunk, (u16)(sizeof(chunk) - 1u));
	chunk[na] = '\0';
	p = strstr(chunk, "+IPD,");
	if (p == NULL) {
		if (uart1_rx_ring_avail() > 700u)
			uart1_rx_ring_drop(1u);
		return;
	}
	off = (u16)(p - chunk);
	if (sscanf(p, "+IPD,%d,%d:", &lid, &paylen) != 2)
		return;
	if (lid < 0 || lid > 4 || paylen < 1 || paylen > 400)
		return;
	colon = strchr(p, ':');
	if (colon == NULL)
		return;
	body = colon + 1;
	total = (u16)(off + (u16)(body - p) + (u16)paylen);
	if (uart1_rx_ring_avail() < total || na < total)
		return;
	q = body;
	while (q < body + paylen && (unsigned char)*q <= 32u)
		q++;
	if ((u16)((body + paylen) - q) < 3u) {
		uart1_rx_ring_drop(total);
		return;
	}
	if (((unsigned char)q[0] | 32u) != 'g' || ((unsigned char)q[1] | 32u) != 'e' ||
	    ((unsigned char)q[2] | 32u) != 't') {
		uart1_rx_ring_drop(total);
		return;
	}
	tv = (temp_valid != 0u) ? temp_disp : "--";
	(void)snprintf(rsp, sizeof(rsp),
	    "HTTP/1.1 200 OK\r\n"
	    "Content-Type: text/html; charset=utf-8\r\n"
	    "Connection: close\r\n"
	    "\r\n"
	    "<!DOCTYPE html><html><head>"
	    "<meta charset=\"utf-8\"/>"
	    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"/>"
	    "<title>Kitchen</title>"
	    "</head><body>"
	    "<h2 style=\"font-family:system-ui,sans-serif\">Sensor</h2>"
	    "<table border=\"1\" cellpadding=\"6\" style=\"font-family:system-ui;border-collapse:collapse\">"
	    "<tr><td>Temperature</td><td>%s</td></tr>"
	    "<tr><td>MQ-2</td><td>%s</td></tr>"
	    "<tr><td>MQ-5</td><td>%s</td></tr>"
	    "</table></body></html>",
	    tv, mq2_disp, mq5_disp);
	uart1_rx_ring_drop(total);
	if (atk_8266_tcp_send((u8)lid, rsp, (u16)strlen(rsp)) != 0u) {
		(void)snprintf(close_cmd, sizeof(close_cmd), "AT+CIPCLOSE=%d", lid);
		(void)atk_8266_send_cmd(close_cmd, NULL, 20);
		return;
	}
	(void)snprintf(close_cmd, sizeof(close_cmd), "AT+CIPCLOSE=%d", lid);
	(void)atk_8266_send_cmd(close_cmd, "OK", 30);
}
