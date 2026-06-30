#include "at_device.h"
#include "at_socket.h"
#include "at_command.h"
#include "uart_device.h"
#include "tcp_client_test.h"
#include "lcd.h"
#include <string.h>
void at_reset_resp(PAT_Device ptDev)
{
	memset(ptDev->resp_len,0,AT_RESP_MAX_LINE);
    ptDev->resp_line_counts = 0;
    ptDev->resp_status = 0;
}

int at_exec_cmd(PAT_Device ptDev, int8_t *cmd, uint8_t *resp, uint32_t max_len, uint32_t *resp_len, uint32_t timeout)
{
    struct UART_Device *ptUARTDev = ptDev->ptUARTDev;
    int ret = -1;
    uint8_t i=0;
    uint32_t cur_len=0;
    uint32_t total_len=0;
    // 获得锁
    xSemaphoreTake(ptDev->at_lock, portMAX_DELAY);

    at_reset_resp(ptDev);
	
    // 通过串口发送AT命令
    UART_Send(ptUARTDev,(uint8_t *)cmd, strlen((const char *)cmd), timeout);
    //
//    printf("wifi send:%s \r\n",cmd);

    // 等待信号量(后台任务得到返回结果会释放信号量)
    if(pdTRUE == xSemaphoreTake(ptDev->at_resp_sem, timeout))
    {
        if(resp)
        {
            cur_len=0;
            total_len =0;
            //
            for(i=0;i<ptDev->resp_line_counts;i++)
            {
                cur_len = (ptDev->resp_len[i] > max_len)? max_len : ptDev->resp_len[i] ;
                //
                if((total_len+cur_len) <= max_len)
                {
                    memcpy(resp+total_len, ptDev->resp[i], cur_len);
                    //
                    total_len += cur_len;
                }
            }
            //
            *resp_len= total_len;

        }
        ret = ptDev->resp_status;
    }
    // 释放锁
    xSemaphoreGive(ptDev->at_lock);

    return ret;
}

int at_send_datas(PAT_Device ptDev, uint8_t *datas, uint32_t data_len, uint32_t timeout)
{
    struct UART_Device *ptUARTDev = ptDev->ptUARTDev;
    int ret = -1;
    
    // 获得锁
    xSemaphoreTake(ptDev->at_lock, portMAX_DELAY);

    // 通过串口发送AT命令
    ret = UART_Send(ptUARTDev, datas, data_len, timeout);

    // 释放锁
    xSemaphoreGive(ptDev->at_lock);      

    return ret;
}
int wait_send_state(PAT_Device ptDev,uint32_t timeout) 
{
    int ret = -1;
    //    
    if(pdTRUE == xSemaphoreTake(ptDev->at_resp_sem, timeout))
    {
        ret = ptDev->resp_status;
    }
    //
    return  ret;
}
