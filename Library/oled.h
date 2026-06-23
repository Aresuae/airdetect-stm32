#ifndef __OLED_H
#define __OLED_H 
 
#include "sys.h"
#include "stdlib.h"	
#include "delay.h"

/* SSD1306 7 位 I2C 地址多为 0x3C（写 0x78）；部分模组为 0x3D（写 0x7A）。
 * 接线 PB6=SCL、PB7=SDA、共地、3.3V 仍不亮时，可改为 0x7A 再编译。
 * 须为 4 线 I2C 屏（GND,VCC,SCL,SDA）；7 针多为 SPI，接 PB6/PB7 也不会亮。 */
#ifndef OLED_I2C_ADDR8_W
#define OLED_I2C_ADDR8_W 0x78u
#endif

/* SSD1306 段/列扫描：多数 0.96" I2C 屏为 A1+C8；若整屏仍左右镜像或上下颠倒，改为 1 试 A0+C0。 */
#ifndef OLED_SEGCOM_ALT
#define OLED_SEGCOM_ALT 0
#endif

/* OLED_Init 内 I2C 探针：从机在地址字节后拉低 SDA 应答时为 1，可在 main 里据此决定是否蜂鸣 */
extern volatile u8 g_oled_i2c_ack_ok;

/*
 * 引脚与江科大例程差异（易踩坑）：
 * - 本仓库默认：PB6=SCL，PB7=SDA（软件 I2C，与 VCC 无关；供电仍接模组 3.3V/GND）。
 * - 江科大常见 0.96" I2C OLED：PB8=SCL，PB9=SDA（与芯片硬件 I2C1 脚一致）。
 * 若你按视频把屏接到 PB8/PB9，而程序仍为 PB6/PB7，屏永远不会亮 → 下面改为 1 或改杜邦线。
 */
#ifndef OLED_PIN_STYLE_JKD
#define OLED_PIN_STYLE_JKD 0 /* 0: PB6/PB7  1: 江科大 PB8/PB9 */
#endif

#if OLED_PIN_STYLE_JKD
#define OLED_PIN_SCL GPIO_Pin_8
#define OLED_PIN_SDA GPIO_Pin_9
#else
#define OLED_PIN_SCL GPIO_Pin_6
#define OLED_PIN_SDA GPIO_Pin_7
#endif

//-----------------OLED端口定义----------------

#define OLED_SCLK_Clr() GPIO_ResetBits(GPIOB, OLED_PIN_SCL)
#define OLED_SCLK_Set() GPIO_SetBits(GPIOB, OLED_PIN_SCL)

#define OLED_SDIN_Clr() GPIO_ResetBits(GPIOB, OLED_PIN_SDA)
#define OLED_SDIN_Set() GPIO_SetBits(GPIOB, OLED_PIN_SDA)
 
 
 
#define OLED_CMD  0	//写命令
#define OLED_DATA 1	//写数据

void OLED_ClearPoint(u8 x,u8 y);
void OLED_ColorTurn(u8 i);
void OLED_DisplayTurn(u8 i);
void I2C_Start(void);
void I2C_Stop(void);
void I2C_WaitAck(void);
void Send_Byte(u8 dat);
void OLED_WR_Byte(u8 dat,u8 cmd);
void OLED_DisPlay_On(void);
void OLED_DisPlay_Off(void);
void OLED_Refresh(void);
/* Push only SSD1306 pages [page_start .. page_end] inclusive (0..7). Less I2C than OLED_Refresh. */
void OLED_RefreshPages(u8 page_start, u8 page_end_inclusive);
/* Clear GRAM for one 16px-high row; y must be 0,16,32,48. Does not refresh panel. */
void OLED_ClearGramLine16(u8 y);
/* Clear a horizontal strip [x0, x0+width_px) for 16px row y (0,16,32,48); no panel refresh. */
void OLED_ClearGramSpan16(u8 x0, u8 width_px, u8 y);
void OLED_ClearGramBuffer(void);
void OLED_Clear(void);
void OLED_DrawPoint(u8 x,u8 y);
void OLED_DrawLine(u8 x1,u8 y1,u8 x2,u8 y2);
void OLED_DrawCircle(u8 x,u8 y,u8 r);
void OLED_ShowChar(u8 x,u8 y,u8 chr,u8 size1);
void OLED_ShowString(u8 x, u8 y, const char *chr, u8 size1);
void OLED_ShowNum(u8 x,u8 y,u32 num,u8 len,u8 size1);
void OLED_ShowChinese(u8 x,u8 y,u8 num,u8 size1);
void OLED_ShowChinese2(u8 x,u8 y,u8 num,u8 size1);
void OLED_ShowChinese3(u8 x,u8 y,u8 num,u8 size1);
void OLED_ScrollDisplay(u8 num,u8 space);
void OLED_WR_BP(u8 x,u8 y);
void OLED_ShowPicture(u8 x0,u8 y0,u8 x1,u8 y1,u8 BMP[]);
/* 初始化 PB6/PB7 软件 I2C 与 SSD1306，清屏并点亮；须先 delay_init */
void OLED_Init(void);
void OLED_ScreenFill(u8 pattern);
void OLED_SetContrast(u8 level);
void OLED_SelfTest_Visual(void);

#endif