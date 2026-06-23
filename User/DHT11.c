/*
 * DHT11 示例驱动（F103）：默认数据线 PA6（与当前厨房工程 DS18 的 PA3 区分）。
 * 若使用 DHT11，请在硬件上接 PA6 并在工程中启用本文件；否则可从工程中排除。
 */
#include "DHT11.h"

#define DHT_GPIO       GPIOA
#define DHT_PIN        GPIO_Pin_6
#define DHT_RCC        RCC_APB2Periph_GPIOA

static void dht11_outputmode(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(DHT_RCC, ENABLE);
	GPIO_InitStructure.GPIO_Pin = DHT_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DHT_GPIO, &GPIO_InitStructure);
}

static void dht11_inputmode(void)
{
	GPIO_InitTypeDef GPIO_InitStructure;

	RCC_APB2PeriphClockCmd(DHT_RCC, ENABLE);
	GPIO_InitStructure.GPIO_Pin = DHT_PIN;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DHT_GPIO, &GPIO_InitStructure);
}

static uint32_t dht11_start(void)
{
	uint32_t i;

	dht11_outputmode();
	GPIO_ResetBits(DHT_GPIO, DHT_PIN);
	delay_ms(20);
	GPIO_SetBits(DHT_GPIO, DHT_PIN);
	delay_us(30);

	dht11_inputmode();

	i = 0;
	while (i < 100) {
		if (GPIO_ReadInputDataBit(DHT_GPIO, DHT_PIN) == Bit_RESET)
			break;
		i++;
		delay_us(1);
	}
	if (i >= 100)
		return 1;

	i = 0;
	while (i < 100) {
		if (GPIO_ReadInputDataBit(DHT_GPIO, DHT_PIN))
			break;
		i++;
		delay_us(1);
	}
	if (i >= 100)
		return 2;

	return 0;
}

static uint8_t dht11_readbyte(void)
{
	int i;
	uint8_t d = 0;

	while (GPIO_ReadInputDataBit(DHT_GPIO, DHT_PIN) == Bit_SET)
		;

	for (i = 0; i < 8; i++) {
		while (GPIO_ReadInputDataBit(DHT_GPIO, DHT_PIN) == Bit_RESET)
			;
		delay_us(40);
		if (GPIO_ReadInputDataBit(DHT_GPIO, DHT_PIN))
			d |= (uint8_t)(1u << (unsigned)(7 - i));
		while (GPIO_ReadInputDataBit(DHT_GPIO, DHT_PIN) == Bit_SET)
			;
	}

	return d;
}

int dht11_read_data(uint8_t *buf)
{
	int i = 0;

	while (i < 100) {
		if (dht11_start() == 0)
			break;
		i++;
		delay_us(1);
	}
	if (i >= 100)
		return -1;

	for (i = 0; i < 5; i++)
		buf[i] = dht11_readbyte();

	if (buf[4] != buf[0] + buf[1] + buf[2] + buf[3])
		return -2;

	return 0;
}
