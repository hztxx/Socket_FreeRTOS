#ifndef _TCP_client_test_H
#define _TCP_client_test_H

#include "main.h"

void lcd_safe_print(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t size, char *str, uint16_t color);
void tcp_client_test_task(void *arg);
void test_init();
void  TCP_cline_task_Create();
#endif

