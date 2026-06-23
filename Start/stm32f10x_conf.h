/**
  ******************************************************************************
  * @file    stm32f10x_conf.h
  * @brief   Library configuration: which StdPeriph headers/drivers are used.
  *          Place this file in the same include path as stm32f10x.h (.\Start).
  ******************************************************************************
  */

#ifndef __STM32F10x_CONF_H
#define __STM32F10x_CONF_H

#ifdef USE_FULL_ASSERT
#include "stdint.h"
void assert_failed(uint8_t *file, uint32_t line);
#define assert_param(expr) ((expr) ? (void)0 : assert_failed((uint8_t *)__FILE__, __LINE__))
#else
#define assert_param(expr) ((void)0)
#endif

#include "stm32f10x_adc.h"
#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_usart.h"
#include "misc.h"

#endif /* __STM32F10x_CONF_H */
