#include "uart.h"
#include "delay.h"
#include "stdarg.h"
#include "stdio.h"
#include "string.h"

u8 USART1_TX_BUF[USART1_MAX_SEND_LEN];

#ifdef USART1_RX_EN
u8 USART1_RX_BUF[USART1_MAX_RECV_LEN];
u16 USART1_RX_STA = 0;

/* CWJAP 会连续输出多行，512 易丢「OK」；加大以降低误判断网失败 */
#define UART_RB_SZ 1536u

static u8 s_uart_rb[UART_RB_SZ];
static volatile u16 s_uart_rb_w;
static volatile u16 s_uart_rb_r;
static volatile u16 s_uart_rb_cnt;

static void uart_rb_push(u8 b)
{
	u16 w = s_uart_rb_w;

	if (s_uart_rb_cnt >= UART_RB_SZ) {
		s_uart_rb_r = (u16)((s_uart_rb_r + 1u) % UART_RB_SZ);
		s_uart_rb_cnt--;
	}
	s_uart_rb[w] = b;
	s_uart_rb_w = (u16)((w + 1u) % UART_RB_SZ);
	s_uart_rb_cnt++;
}

static u8 uart_rb_peek_at(u16 idx)
{
	return s_uart_rb[(u16)((s_uart_rb_r + idx) % UART_RB_SZ)];
}

void uart1_rx_clear(void)
{
	USART1_RX_STA = 0;
	memset(USART1_RX_BUF, 0, sizeof(USART1_RX_BUF));
	s_uart_rb_r = 0;
	s_uart_rb_w = 0;
	s_uart_rb_cnt = 0;
}

u16 uart1_rx_ring_avail(void)
{
	return (u16)s_uart_rb_cnt;
}

u16 uart1_rx_ring_peek_copy(u8 *dst, u16 maxn)
{
	u16 i, n = (u16)s_uart_rb_cnt;

	if (maxn == 0u)
		return 0u;
	if (n > maxn)
		n = maxn;
	for (i = 0; i < n; i++)
		dst[i] = uart_rb_peek_at(i);
	return n;
}

u8 uart1_rx_ring_contains(const char *needle)
{
	u16 nl, i, j;
	u16 cnt = (u16)s_uart_rb_cnt;

	if (needle == NULL)
		return 0u;
	nl = (u16)strlen(needle);
	if (nl == 0u || cnt < nl)
		return 0u;
	for (i = 0; i + nl <= cnt; i++) {
		for (j = 0; j < nl; j++) {
			if (uart_rb_peek_at((u16)(i + j)) != (u8)needle[j])
				break;
		}
		if (j == nl)
			return 1u;
	}
	return 0u;
}

void uart1_rx_ring_drop(u16 n)
{
	while (n != 0u && s_uart_rb_cnt != 0u) {
		s_uart_rb_r = (u16)((s_uart_rb_r + 1u) % UART_RB_SZ);
		s_uart_rb_cnt--;
		n--;
	}
}

void uart1_rx_ring_drop_through(const char *needle)
{
	u16 nl, i, j;
	u16 cnt = (u16)s_uart_rb_cnt;

	if (needle == NULL)
		return;
	nl = (u16)strlen(needle);
	if (nl == 0u || cnt < nl)
		return;
	for (i = 0; i + nl <= cnt; i++) {
		for (j = 0; j < nl; j++) {
			if (uart_rb_peek_at((u16)(i + j)) != (u8)needle[j])
				break;
		}
		if (j == nl) {
			uart1_rx_ring_drop((u16)(i + nl));
			return;
		}
	}
}

void USART1_IRQHandler(void)
{
	while (USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)
		uart_rb_push((u8)USART_ReceiveData(USART1));
}
#endif

void UART1_Config(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	USART_InitTypeDef USART_InitStructure;
	NVIC_InitTypeDef NVIC_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	USART_DeInit(USART1);

	USART_InitStructure.USART_BaudRate = 115200;
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
	USART_Init(USART1, &USART_InitStructure);

#ifdef USART1_RX_EN
	USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
	NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
	NVIC_Init(&NVIC_InitStructure);
	uart1_rx_clear();
#endif

	USART_Cmd(USART1, ENABLE);
}

void u1_printf(char *fmt, ...)
{
	u16 i, j;
	va_list ap;

	va_start(ap, fmt);
	vsprintf((char *)USART1_TX_BUF, fmt, ap);
	va_end(ap);
	i = (u16)strlen((const char *)USART1_TX_BUF);
	for (j = 0; j < i; j++) {
		while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET)
			;
		USART_SendData(USART1, (uint8_t)USART1_TX_BUF[j]);
	}
}

void send_string(char *arr)
{
	while (*arr) {
		while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET)
			;
		USART_SendData(USART1, *arr++);
	}
}
