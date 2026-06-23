#ifndef _MQ5_H
#define _MQ5_H

#include "sys.h"
#include "delay.h"
#include "math.h"

#define MQ5_READ_TIMES	10

void MQ5_Init(void);
float MQ5_Get_Vol(void);
float MQ5_GetPPM(void);

#endif
