#ifndef _UART_H
#define _UART_H

#include "sys.h"

#define USART1_MAX_RECV_LEN    500
#define USART1_MAX_SEND_LEN    500
#define USART1_RX_EN           1

extern u8 USART1_RX_BUF[USART1_MAX_RECV_LEN];
extern u8 USART1_TX_BUF[USART1_MAX_SEND_LEN];
extern u16 USART1_RX_STA;

void UART1_Config(void);
void u1_printf(char *fmt, ...);
void send_string(char *arr);
void uart1_rx_clear(void);

/* Ring buffer fed by USART1 RX ISR (for +IPD / HTTP). */
u16 uart1_rx_ring_peek_copy(u8 *dst, u16 maxn);
u16 uart1_rx_ring_avail(void);
u8 uart1_rx_ring_contains(const char *needle);
void uart1_rx_ring_drop(u16 n);
void uart1_rx_ring_drop_through(const char *needle);

#endif
