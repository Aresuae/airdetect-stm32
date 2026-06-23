#include "board.h"

void board_init(void)
{
	GPIO_InitTypeDef g;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);

	/* PA8 LED、PA11 蜂鸣器、PA12 继电器 IN（低电平触发：常态输出高释放）。 */
	g.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_11 | GPIO_Pin_12;
	g.GPIO_Mode = GPIO_Mode_Out_PP;
	g.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &g);
	GPIO_ResetBits(GPIOA, GPIO_Pin_8 | GPIO_Pin_11);
	GPIO_SetBits(GPIOA, GPIO_Pin_12);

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
	g.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOB, &g);
}
