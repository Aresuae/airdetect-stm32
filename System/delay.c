#include "delay.h"

static u8 fac_us;
static u16 fac_ms;

/*
 * SysTick 计数时钟 = HCLK/8（与正点原子例程一致），配合 SystemCoreClock（通常为 72 MHz）。
 * 不调用 SPL 的 SysTick_CLKSourceConfig，避免强依赖 misc.c 仅用于此处。
 */
void delay_init(void)
{
	SysTick->CTRL &= ~SysTick_CTRL_CLKSOURCE_Msk;
	fac_us = (u8)(SystemCoreClock / 8000000U);
	if (fac_us == 0)
		fac_us = 1;
	fac_ms = (u16)((u32)fac_us * 1000U);
}

void delay_us(u32 nus)
{
	u32 temp;

	SysTick->LOAD = nus * fac_us;
	SysTick->VAL = 0;
	SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
	do {
		temp = SysTick->CTRL;
	} while ((temp & 1U) && !(temp & (1U << 16)));
	SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
	SysTick->VAL = 0;
}

void delay_ms(u16 nms)
{
	u32 temp;

	SysTick->LOAD = (u32)nms * fac_ms;
	SysTick->VAL = 0;
	SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
	do {
		temp = SysTick->CTRL;
	} while ((temp & 1U) && !(temp & (1U << 16)));
	SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
	SysTick->VAL = 0;
}
