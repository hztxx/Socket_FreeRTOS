#include "at_socket.h"
#include "at_command.h"
#include "at_device.h"
#include "stdio.h"
#include "string.h"
#include "tcp_client_test.h"
#include "lcd.h"

#define SERVER_IP "192.168.74.134"
#define SERVER_PORT 8888

static UART_Device *dev=NULL;
SemaphoreHandle_t lcdMutex;

void test_init()
{
	lcd_init();
	lcdMutex = xSemaphoreCreateMutex();
}
void  TCP_cline_task_Create()
{
	xTaskCreate(tcp_client_test_task, "tcp_client_test_task", 512*8, NULL, osPriorityNormal, NULL);
}
// LCD线程安全打印
void lcd_safe_print(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t size, char *str, uint16_t color)
{
    xSemaphoreTake(lcdMutex, portMAX_DELAY);
    lcd_show_string(x, y, w, h, size, str, color);
    xSemaphoreGive(lcdMutex);
}
void tcp_client_test_task(void *arg)
{
	int ret = at_init("stm32_dma_uart1");
    if (ret == 0) 
	{        
		lcd_safe_print(0, 0, 240, 24, 24, "init ok", RED);
    } 
	else 
	{
        lcd_safe_print(0, 0, 240, 24, 24, "init no", RED);
    }
    ret = at_connect_ap("vivo X90s", "11111111");
    if (ret == 0) {        
		lcd_safe_print(0, 24, 240, 24, 24, "wifi ok", RED);
    } else {
        lcd_safe_print(0, 24, 240, 24, 24, "wifi no", RED);
    }
    int iSocketClient;
    struct sockaddr_in tSocketServerAddr;
	iSocketClient = (int)socket(AF_INET, SOCK_STREAM, 0);
	tSocketServerAddr.sin_family = AF_INET;
    tSocketServerAddr.sin_port = htons(SERVER_PORT);  /* host to net, short */
    int rc = inet_pton(tSocketServerAddr.sin_family, SERVER_IP, &(tSocketServerAddr.sin_addr));
	if(rc <= 0)
    {
        return ;
    }
    memset(tSocketServerAddr.sin_zero, 0, 8);
	
	int iRet = connect(iSocketClient, (const struct sockaddr*)&tSocketServerAddr, sizeof(struct sockaddr));
    if(-1 == iRet)
    {
        return ;
    }
	
	while(1)
	{
		char ucSendBuf[60]={"helloword\r\n"};
        uint8_t ucRecvBuf[300];
        int iRecvLen;
		memset(ucRecvBuf,0,sizeof(ucRecvBuf));
		iRecvLen = recv(iSocketClient, (char*)ucRecvBuf, 200, 0);
		if(iRecvLen > 0)
        {
            ucRecvBuf[iRecvLen] = '\0';
            //
			char Buf[64];
			snprintf(Buf, sizeof(Buf),"%s",ucRecvBuf);
			lcd_safe_print(0, 96, 240, 24, 24, Buf, RED);
            //printf("recv tcp data: %s\n",ucRecvBuf);
            //
            send(iSocketClient, ucRecvBuf, strlen((char*)ucRecvBuf), 0);
        }
		
	}
	
}
//void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
//{
//    (void)xTask;
//	char Buf[64];
//	snprintf(Buf, sizeof(Buf),"%s",pcTaskName);
//	lcd_safe_print(0, 96, 240, 24, 24, Buf, RED);
//    while(1);
//}
