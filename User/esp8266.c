#include "esp8266.h"
#include "wifi_cloud.h"
#include "stm32f10x_usart.h"

volatile u8 g_wifi_module_ok = 0;

/* 头文件声明但未实现时，链接占位（未调用则无副作用） */
u8 atk_8266_quit_trans(void)
{
	return 1;
}
 
void atk_8266_start_trans(void)
{
#if WIFI_CLOUD_STA
	g_wifi_module_ok = 0u;
	delay_ms(800);
	delay_ms(800);
	wifi_cloud_sta_boot();
#else
	u8 ret;
	u8 ok_at = 0u;
	u8 ok_srv = 0u;
	int i;

	g_wifi_module_ok = 0u;

	delay_ms(800);
	delay_ms(800);

	for (i = 0; i < 15; i++) {
		if (atk_8266_send_cmd("AT", "OK", 30) == 0) {
			ok_at = 1u;
			break;
		}
		delay_ms(200);
	}
	if (ok_at != 0u)
		printf("AT ok\n");
	else
		printf("AT fail (retry)\n");
	delay_ms(200);

	(void)atk_8266_send_cmd("ATE0", "OK", 30);
	delay_ms(100);

	(void)atk_8266_send_cmd("AT+RST", NULL, 100);
	delay_ms(3500);
	uart1_rx_clear();

	for (i = 0; i < 12; i++) {
		if (atk_8266_send_cmd("AT", "OK", 30) == 0) {
			ok_at = 1u;
			break;
		}
		delay_ms(200);
	}

	ret = atk_8266_send_cmd("AT+CWMODE=2", "OK", 150);
	if (ret == 0)
		printf("AT+CWMODE=2\n");
	else
		printf("AT+CWMODE fail\n");
	delay_ms(500);

	ret = atk_8266_send_cmd("AT+CWSAP=\"ESP8266-ly\",\"123456789\",11,0", "OK", 150);
	if (ret == 0)
		printf("AT+CWSAP ok\n");
	else
		printf("AT+CWSAP fail\n");
	delay_ms(500);

	ret = atk_8266_send_cmd("AT+CIPMUX=1", "OK", 80);
	if (ret == 0)
		printf("AT+CIPMUX=1\n");
	else
		printf("AT+CIPMUX=1 fail\n");
	delay_ms(300);

	(void)atk_8266_send_cmd("AT+CIPSERVER=0", "OK", 40);
	delay_ms(150);

	/* Port 80 fails on some AT builds; 333 is a common default when port is omitted. */
	ret = atk_8266_send_cmd("AT+CIPSERVER=1,80", "OK", 300);
	if (ret != 0)
		ret = atk_8266_send_cmd("AT+CIPSERVER=1,333", "OK", 300);
	if (ret != 0)
		ret = atk_8266_send_cmd("AT+CIPSERVER=1", "OK", 300);
	ok_srv = (u8)(ret == 0 ? 1u : 0u);
	if (ret == 0)
		printf("AT+CIPSERVER ok\n");
	else
		printf("AT+CIPSERVER fail\n");
	delay_ms(300);

	/* Hotspot can work even if the very first AT probe failed after RST. */
	g_wifi_module_ok = (ok_srv != 0u) ? 1u : 0u;
#endif
}
 
u8 atk_8266_check_cmd(char *str)
{
	return uart1_rx_ring_contains(str) ? 1u : 0u;
}
 
//向atk_8266发送命令
//cmd:发送的命令字符串; ack:期待的应答结果,如果为空,则表示不需要等待应答;waittime:等待时间(单位:10ms)
//返回值:0,发送成功(得到了期待的应答结果);1,发送失败
u8 atk_8266_send_cmd(char *cmd, char *ack,u16 waittime)
{
	u8 res=0;
	uart1_rx_clear();
	u1_printf("%s\r\n",cmd);//发送命令
	
	if (ack && waittime) {
		while (--waittime) {
			delay_ms(100);
			if (atk_8266_check_cmd(ack)) {
				printf("ack:%s\r\n", (u8 *)ack);
				uart1_rx_clear();
				break;
			}
			/* Do not clear the ring each tick: "OK" may straddle 100 ms windows. */
		}
		if (waittime == 0) {
			res = 1;
			uart1_rx_clear();
		}
	}
	return res;
}
 
//向atk_8266发送数据
//cmd:发送的命令字符串;waittime:等待时间(单位:10ms)
//返回值:发送数据后，服务器的返回验证码
u8* atk_8266_send_data(char  *cmd,u16 waittime)
{
	char temp[5];
	char *ack=temp;
	uart1_rx_clear();
	u1_printf("%s\r\n",cmd);//发送命令
	if(waittime)//需要等待应答
	{
		while(--waittime)//等待倒计时
		{
			delay_ms(10);
			if(USART1_RX_STA&0X8000)//接收到期待的应答结果
			{
				{
					u16 L = USART1_RX_STA & 0x7fff;
					if (L >= USART1_MAX_RECV_LEN)
						L = USART1_MAX_RECV_LEN - 1;
					USART1_RX_BUF[L] = 0;
				}
				ack=(char*)USART1_RX_BUF;
				printf("ack:%s\r\n",(u8*)ack);
				uart1_rx_clear();
				break;
			}
		}
	}
	return (u8*)ack;
}

u8 atk_8266_tcp_send(u8 link_id, const char *data, u16 len)
{
	char cmd[40];
	u16 k;
	u32 t;

	if (data == NULL || len == 0u || len > 450u)
		return 1u;
	snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u,%u", (unsigned)link_id, (unsigned)len);
	uart1_rx_clear();
	u1_printf("%s\r\n", cmd);
	for (t = 0; t < 500u; t++) {
		delay_ms(5);
		if (uart1_rx_ring_contains(">")) {
			uart1_rx_ring_drop_through(">");
			break;
		}
	}
	if (t >= 500u)
		return 1u;
	for (k = 0; k < len; k++) {
		while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
			;
		USART_SendData(USART1, (u8)data[k]);
	}
	for (t = 0; t < 600u; t++) {
		delay_ms(5);
		if (uart1_rx_ring_contains("SEND OK")) {
			uart1_rx_ring_drop_through("SEND OK");
			return 0u;
		}
	}
	return 1u;
}

u8 atk_8266_tcp_send0(const char *data, u16 len)
{
	char cmd[24];
	u16 k;
	u32 t;

	if (data == NULL || len == 0u || len > 450u)
		return 1u;
	(void)snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u", (unsigned)len);
	uart1_rx_clear();
	u1_printf("%s\r\n", cmd);
	for (t = 0; t < 500u; t++) {
		delay_ms(5);
		if (uart1_rx_ring_contains(">")) {
			uart1_rx_ring_drop_through(">");
			break;
		}
	}
	if (t >= 500u)
		return 1u;
	for (k = 0; k < len; k++) {
		while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
			;
		USART_SendData(USART1, (u8)data[k]);
	}
	for (t = 0; t < 600u; t++) {
		delay_ms(5);
		if (uart1_rx_ring_contains("SEND OK")) {
			uart1_rx_ring_drop_through("SEND OK");
			return 0u;
		}
	}
	return 1u;
}