#ifndef _WIFI_HTTP_H
#define _WIFI_HTTP_H

#include "sys.h"

/*
 * SoftAP + TCP server: when a browser opens http://192.168.4.1/ ,
 * ESP8266 forwards GET as +IPD on USART1; we reply with a tiny HTML table.
 * Call once per main loop after str_temp / str_smog / str_mq5 are updated.
 */
void wifi_http_poll(const char *temp_disp, const char *mq2_disp, const char *mq5_disp, u8 temp_valid);

#endif
