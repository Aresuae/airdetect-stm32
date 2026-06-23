#include "ds18b20.h"
#include "delay.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"

/* 与 README / main 注释一致：DQ = PA3。若改脚位，同步改 DS_GPIO / DS_PIN_N / DS_PIN_BITS。 */
#define DS_GPIO       GPIOA
#define DS_RCC        RCC_APB2Periph_GPIOA
#define DS_PIN_N      3u
#define DS_PIN_BITS   GPIO_Pin_3

#define GPIO_DATA_MSK (0xFFFFFFFFU & (~(0x0FU << (4U * DS_PIN_N))))

/* CRL  nibbles: 0x3 = PP out 50MHz, 0x8 = 上拉输入（与常见正点原子 DS18B20 例程一致） */
#define DQ_CRL_OUT()  do { (DS_GPIO)->CRL &= GPIO_DATA_MSK; (DS_GPIO)->CRL |= 3U << (4U * DS_PIN_N); } while (0)
#define DQ_CRL_IN()   do { (DS_GPIO)->CRL &= GPIO_DATA_MSK; (DS_GPIO)->CRL |= 8U << (4U * DS_PIN_N); } while (0)

#define DQ_OUT_H()    (PAout(3) = 1)
#define DQ_OUT_L()    (PAout(3) = 0)
#define DQ_IN_RD()    (PAin(3))

static void ds18b20_port_init_once(void)
{
	static u8 s_done;
	GPIO_InitTypeDef g;

	if (s_done)
		return;
	s_done = 1;

	RCC_APB2PeriphClockCmd(DS_RCC, ENABLE);
	g.GPIO_Pin = DS_PIN_BITS;
	g.GPIO_Mode = GPIO_Mode_Out_PP;
	g.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DS_GPIO, &g);
	GPIO_SetBits(DS_GPIO, DS_PIN_BITS);
}

/*
 * 复位 + 存在脉冲检测（等价于参考代码 DS18B20_Rst + DS18B20_Check）。
 * 返回 1：检测到从机；返回 0：失败。
 */
static u8 dq_reset(void)
{
	ds18b20_port_init_once();

	DQ_CRL_OUT();
	DQ_OUT_L();
	delay_us(750);
	DQ_OUT_H();
	delay_us(15);

	{
		u16 retry = 0;

		DQ_CRL_IN();
		while (DQ_IN_RD() && retry < 200u) {
			retry++;
			delay_us(1);
		}
		if (retry >= 200u)
			return 0;

		retry = 0;
		while (!DQ_IN_RD() && retry < 240u) {
			retry++;
			delay_us(1);
		}
		if (retry >= 240u)
			return 0;
	}

	return 1;
}

static u8 dq_read_bit(void)
{
	u8 data;

	DQ_CRL_OUT();
	DQ_OUT_L();
	delay_us(2);
	DQ_OUT_H();
	DQ_CRL_IN();
	delay_us(12);
	data = DQ_IN_RD() ? 1u : 0u;
	delay_us(50);
	return data;
}

static u8 dq_read_byte(void)
{
	u8 i, j, dat = 0;

	for (i = 1u; i <= 8u; i++) {
		j = dq_read_bit();
		dat = (u8)((j << 7) | (dat >> 1));
	}
	return dat;
}

static void dq_write_byte(u8 dat)
{
	u8 j;
	u8 testb;

	DQ_CRL_OUT();
	for (j = 1u; j <= 8u; j++) {
		testb = (u8)(dat & 0x01u);
		dat >>= 1;
		if (testb) {
			DQ_OUT_L();
			delay_us(2);
			DQ_OUT_H();
			delay_us(60);
		} else {
			DQ_OUT_L();
			delay_us(60);
			DQ_OUT_H();
			delay_us(2);
		}
	}
}

int ds18b20_init(void)
{
	return dq_reset() ? 0 : -1;
}

int ds18b20_read_temp_c(signed char *temp_c)
{
	u8 a, b;
	int16_t raw;

	if (!temp_c)
		return -1;
	if (!dq_reset())
		return -2;

	dq_write_byte(0xCC);
	dq_write_byte(0x44);
	delay_ms(800);

	if (!dq_reset())
		return -3;

	dq_write_byte(0xCC);
	dq_write_byte(0xBE);
	a = dq_read_byte();
	b = dq_read_byte();

	raw = (int16_t)(((uint16_t)b << 8) | a);
	*temp_c = (signed char)(raw / 16);
	return 0;
}
