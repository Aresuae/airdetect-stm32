#ifndef _ADC_H
#define _ADC_H

#include "sys.h"

void adc1_sensors_init(void);
uint16_t adc1_sample(uint8_t ADC_Channel);

#endif
