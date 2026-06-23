#ifndef _BOARD_H
#define _BOARD_H

#include "sys.h"

/*
 * 按键板类型（Keil 里可用 -DBOARD_4KEY_PAD=1 切到 K1 在 PA7 的模块）
 * BOARD_4KEY_PAD=0（默认）：四键在 PB0/PB1/PB12/PB13 — +1 / −1 / 模式 / 信息（与常见「独立按键」排针一致）
 * BOARD_4KEY_PAD=1：K1 改到 PA7(+1)，K2 仍为 PB0(−1)，K3/K4 仍为 PB12/PB13
 * BOARD_4KEY_PAD=0 且旧底板：PB14 可作上拉输入，固件不读作功能键
 */
#ifndef BOARD_4KEY_PAD
#define BOARD_4KEY_PAD 0
#endif

#if BOARD_4KEY_PAD
#define KEY_ADD_DOWN     (GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_7) == Bit_RESET)
#define KEY_SUB_DOWN     (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0) == Bit_RESET)
#else
#define KEY_ADD_DOWN     (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_0) == Bit_RESET)
#define KEY_SUB_DOWN     (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_1) == Bit_RESET)
#endif
#define KEY_MODE_DOWN    (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_12) == Bit_RESET)
#define KEY_INFO_DOWN    (GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_13) == Bit_RESET)
/* OLED「冻结」功能已移除；无 PB14 功能键。 */

#define LED_ON()   GPIO_SetBits(GPIOA, GPIO_Pin_8)
#define LED_OFF()  GPIO_ResetBits(GPIOA, GPIO_Pin_8)
/*
 * 本工程默认按实际板：有源蜂鸣器两线「正极→PA11、负极→GND」，高电平响（BEEP_GPIO_DRIVE_ON_HIGH=1）。
 * 报警时 main.c 默认 ALARM_BEEP_SLOW_PULSE：蜂鸣器与 PA8 灯同相奇偶轮替，减轻 IO 与供电压力。
 * 若为无源蜂鸣片需 PWM；若模块为低电平触发则 Keil 加 -DBEEP_GPIO_DRIVE_ON_HIGH=0。
 * 若改为三极管从 5V 驱动蜂鸣器且可常响，Keil 加 -DALARM_BEEP_SLOW_PULSE=0。
 */
#ifndef BEEP_GPIO_DRIVE_ON_HIGH
#define BEEP_GPIO_DRIVE_ON_HIGH 1
#endif
#if BEEP_GPIO_DRIVE_ON_HIGH
#define BEEP_ON()  GPIO_SetBits(GPIOA, GPIO_Pin_11)
#define BEEP_OFF() GPIO_ResetBits(GPIOA, GPIO_Pin_11)
#else
#define BEEP_ON()  GPIO_ResetBits(GPIOA, GPIO_Pin_11)
#define BEEP_OFF() GPIO_SetBits(GPIOA, GPIO_Pin_11)
#endif
/* 1 路继电器 IN→PA12，低电平吸合：拉低=风扇/负载上电，拉高=释放（board_init 已默认拉高）。 */
#define RELAY_FAN_ON()   GPIO_ResetBits(GPIOA, GPIO_Pin_12)
#define RELAY_FAN_OFF()  GPIO_SetBits(GPIOA, GPIO_Pin_12)

void board_init(void);

#endif
