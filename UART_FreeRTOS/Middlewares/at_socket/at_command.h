#ifndef _AT_COMMAND_H_
#define _AT_COMMAND_H_ 

#include "at_device.h"

int at_exec_cmd(PAT_Device ptDev, int8_t *cmd, uint8_t *resp, uint32_t max_len, uint32_t *resp_len, uint32_t timeout);
void at_reset_resp(PAT_Device ptDev);
int at_send_datas(PAT_Device ptDev, uint8_t *datas, uint32_t data_len, uint32_t timeout);
int wait_send_state(PAT_Device ptDev,uint32_t timeout);
#endif