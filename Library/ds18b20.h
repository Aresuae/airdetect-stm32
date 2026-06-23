#ifndef _DS18B20_H
#define _DS18B20_H

#include "sys.h"

/* 上电后可选调用：仅复位 + 检测存在脉冲，便于确认接线与上拉。返回 0 成功，-1 无应答。 */
int ds18b20_init(void);
int ds18b20_read_temp_c(signed char *temp_c);

#endif
