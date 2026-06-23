#include "mq2.h"
#include "adc.h"

#define RL	     10
#define R0	     26

void MQ2_Init(void)
{
	adc1_sensors_init();
}

uint32_t MQ2_ADC_Read(void)
{
	return (uint32_t)adc1_sample(ADC_Channel_0);
}

u16 ADC1_Average_Data(u8 ADC_Channel)
{
	u16 temp_val = 0;
	u8 t;

	(void)ADC_Channel;
	for (t = 0; t < SMOG_READ_TIMES; t++) {
		temp_val += (u16)MQ2_ADC_Read();
		delay_ms(5);
	}
	temp_val /= SMOG_READ_TIMES;
	return temp_val;
}

float Smog_Get_Vol(void)
{
	u16 adc_value = 0;
	float voltage = 0;

	adc_value = ADC1_Average_Data(ADC_Channel_0);
	delay_ms(5);
	voltage = (3.3 / 4096.0) * (adc_value);
	return voltage;
}

float Smog_GetPPM(void)
{
	float v = Smog_Get_Vol();
	if (v < 0.001f)
		v = 0.001f;
	float RS = (3.3f - v) / v * RL;
	float ppm = 98.322f * powf(RS / R0, -1.458f);
	if (ppm < 0.0f)
		ppm = 0.0f;
	if (ppm > 9999.0f)
		ppm = 9999.0f;
	return ppm;
}
