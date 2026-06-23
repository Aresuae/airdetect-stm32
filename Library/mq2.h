#ifndef _MQ2_H
#define _MQ2_H

#include "sys.h"
#include "delay.h"
#include "math.h"

#define SMOG_READ_TIMES	10

void MQ2_Init(void);
float Smog_Get_Vol(void);
float Smog_GetPPM(void);

#endif
