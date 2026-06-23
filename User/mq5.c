#include "mq5.h"
#include "adc.h"

#define MQ5_RL		10.0f
#define MQ5_R0		18.0f
#define MQ5_CURVE_A	116.6020682f
#define MQ5_CURVE_B	(-2.055068f)

static u16 mq5_adc_average(void)
{
	u16 temp_val = 0;
	u8 t;

	for (t = 0; t < MQ5_READ_TIMES; t++) {
		temp_val += adc1_sample(ADC_Channel_1);
		delay_ms(5);
	}
	temp_val /= MQ5_READ_TIMES;
	return temp_val;
}

void MQ5_Init(void)
{
	/* PA1 与 MQ-2 共用 adc1_sensors_init，在 MQ2_Init 中已初始化 */
}

float MQ5_Get_Vol(void)
{
	u16 adc_value;
	float voltage;

	adc_value = mq5_adc_average();
	delay_ms(5);
	voltage = (3.3f / 4096.0f) * (float)adc_value;
	return voltage;
}

float MQ5_GetPPM(void)
{
	float v = MQ5_Get_Vol();
	float RS;
	float ppm;

	if (v < 0.001f)
		v = 0.001f;
	RS = (3.3f - v) / v * MQ5_RL;
	ppm = MQ5_CURVE_A * powf(RS / MQ5_R0, MQ5_CURVE_B);
	if (ppm < 0.0f)
		ppm = 0.0f;
	if (ppm > 9999.0f)
		ppm = 9999.0f;
	return ppm;
}
