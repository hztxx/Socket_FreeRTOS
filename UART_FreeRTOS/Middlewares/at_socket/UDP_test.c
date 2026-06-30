#include "at_socket.h"
#include "at_command.h"
#include "at_device.h"
#include "stdio.h"
#include "string.h"
#include "tcp_client_test.h"
#include "lcd.h"
#include "UDP_test.h"
#define UDP_SERVER_IP    ("192.168.74.134")
#define UDP_SERVER_PORT  (9000)
#define UDP_Local_PORT   (8888)
#define UDP_Recv_Max_Len  (512)

static UART_Device *dev=NULL;
//SemaphoreHandle_t lcdMutex;

//void UDP_test_init()
//{
//	lcd_init();
//	lcdMutex = xSemaphoreCreateMutex();
//}
void  UDP_task_Create()
{
	xTaskCreate(UDP_test_task, "UDP_test_task", 512*8, NULL, osPriorityNormal, NULL);
}

void UDP_test_task(void *arg)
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
	int iRet;
	int iAddrLen;
	int iSocketServer;
	int iRecvLen;
	int msg_cnt=0;
	struct sockaddr_in tSocketServerAddr;
	struct sockaddr_in tSocketClientAddr;
	char acRecvBuf[UDP_Recv_Max_Len+2]={0};
	uint8_t Send_Buf[128]={0};
	iSocketServer = (int)socket(AF_INET, SOCK_DGRAM, 0);
	if (-1 == iSocketServer)
	{
		lcd_safe_print(0, 24, 240, 24, 24, "socket error", RED);
		return ;
	}
	tSocketServerAddr.sin_family = AF_INET;
    tSocketServerAddr.sin_port = htons(UDP_Local_PORT);  /* host to net, short */
    tSocketServerAddr.sin_addr.s_addr = INADDR_ANY;//将 IP 地址设置为 INADDR_ANY（值为 0.0.0.0）。
    memset(tSocketServerAddr.sin_zero, 0, 8);
	
	tSocketClientAddr = tSocketServerAddr;
    tSocketClientAddr.sin_port = htons(UDP_SERVER_PORT);
	int rc = inet_pton(tSocketClientAddr.sin_family, UDP_SERVER_IP, &(tSocketClientAddr.sin_addr));
    if(rc <= 0)
    {
        return ;
    }
	memset(tSocketClientAddr.sin_zero, 0, 8); 
	
	iRet = bind(iSocketServer, (const struct sockaddr*)&tSocketServerAddr, sizeof(struct sockaddr));
    if (-1 == iRet)
    {
        lcd_safe_print(0, 24, 240, 24, 24, "bind error!", RED);
        return ;
    }
	
	while(1)
	{
		char Buf[64];
		msg_cnt++;
		snprintf(Buf, sizeof(Buf),"%d",msg_cnt);
		lcd_safe_print(0, 96, 240, 24, 24, Buf, RED);
		iAddrLen = sizeof(struct sockaddr);
		iRecvLen = recvfrom(iSocketServer, acRecvBuf, UDP_Recv_Max_Len, 0, (struct sockaddr*)&tSocketClientAddr, (socklen_t *)&iAddrLen);
        if ((iRecvLen > 0)&&(iRecvLen <= UDP_Recv_Max_Len))
        {
            acRecvBuf[iRecvLen] = '\0';
			
            char ip[20];
            inet_ntop(AF_INET, &tSocketClientAddr.sin_addr, ip, 20);
			// ---------- LCD 显示（使用临时缓冲区） ----------
			char displayBuf[UDP_Recv_Max_Len + 64];
			snprintf(displayBuf, sizeof(displayBuf), "%s", acRecvBuf);
			lcd_safe_print(0, 72, 240, 24, 24, displayBuf, RED);
			
            snprintf((char *)Send_Buf, (sizeof(Send_Buf)-1), "GetMsg %d", msg_cnt);
            iAddrLen = sizeof(tSocketClientAddr);
            sendto(iSocketServer, Send_Buf, strlen((char *)Send_Buf), 0, (struct sockaddr*)&tSocketClientAddr, iAddrLen);

        }
        else if(iRecvLen < 0)
        {
            vTaskDelay(1000);
        }
        else
        {
			snprintf(Buf, sizeof(Buf),"%d",iRecvLen);
			lcd_safe_print(0, 144, 240, 24, 24, Buf, RED);
        }
	}
	closesocket(iSocketServer);
	return ;
}
//void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
//{
//    (void)xTask;
//	char Buf[64];
//	snprintf(Buf, sizeof(Buf),"%s",pcTaskName);
//	lcd_safe_print(0, 96, 240, 24, 24, Buf, RED);
//    while(1);
//}
