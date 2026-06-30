#include "at_socket.h"
#include "at_command.h"
#include "at_device.h"
#include "stdio.h"
#include "string.h"
#include "tcp_client_test.h"
#include "tcp_server_test.h"
#include "lcd.h"

#define SERVER_PORT 8888
#define BACKLOG 10

static UART_Device *dev=NULL;
//SemaphoreHandle_t lcdMutex;

//void test_init()
//{
//	lcd_init();
//	lcdMutex = xSemaphoreCreateMutex();
//}
void  TCP_server_task_Create()
{
	xTaskCreate(TCP_server_task, "TCP_server_task", 512*8, NULL, osPriorityNormal, NULL);
}

void TCP_server_task(void *arg)
{
    int ret = at_init("stm32_dma_uart1");
    if (ret == 0) 
    {        
        lcd_safe_print(0, 0, 240, 24, 24, "init ok", RED);
    } 
    else 
    {
        lcd_safe_print(0, 0, 240, 24, 24, "init no", RED);
        vTaskDelete(NULL); // 初始化失败销毁任务
    }

    ret = at_connect_ap("vivo X90s", "11111111");
    if (ret == 0) 
    {        
        lcd_safe_print(0, 24, 240, 24, 24, "wifi ok", RED);
    } 
    else 
    {
        lcd_safe_print(0, 24, 240, 24, 24, "wifi no", RED);
        vTaskDelete(NULL); // WiFi失败直接退出
    }

    int iSocketServer;
    struct sockaddr_in tSocketServerAddr;
    int iSocketClient;
    struct sockaddr_in tSocketClientAddr;
    uint32_t iAddrLen;
    int msg_cnt = 0;

    // 创建监听socket，增加返回校验
    iSocketServer = (int)socket(AF_INET, SOCK_STREAM, 0);
    if(iSocketServer < 0)
    {
        lcd_safe_print(0, 48, 240, 24, 24, "socket create fail", RED);
        vTaskDelete(NULL);
    }

    memset(&tSocketServerAddr, 0, sizeof(tSocketServerAddr));
    tSocketServerAddr.sin_family = AF_INET;
    tSocketServerAddr.sin_port = htons(SERVER_PORT);
    tSocketServerAddr.sin_addr.s_addr = INADDR_ANY;

    // bind 错误校验
    ret = bind(iSocketServer, (const struct sockaddr*)&tSocketServerAddr, sizeof(struct sockaddr_in));
    if(ret != 0)
    {
        lcd_safe_print(0, 48, 240, 24, 24, "bind fail", RED);
        closesocket(iSocketServer);
        vTaskDelete(NULL);
    }

    // listen 错误校验
    ret = listen(iSocketServer, BACKLOG);
    if(ret != 0)
    {
        lcd_safe_print(0, 48, 240, 24, 24, "listen fail", RED);
        closesocket(iSocketServer);
        vTaskDelete(NULL);
    }

    // 缓冲区static定义，避免栈溢出
    static char ip[20];
    static char ucRecvBuf[512+1];
    static char uc_send_Buf[128+1];
    static char Buf[64];

    while(1)
    {
        iAddrLen = sizeof(tSocketClientAddr);
        // accept阻塞等待客户端，删除错误后置vTaskDelay
        iSocketClient = (int)accept(iSocketServer, (struct sockaddr*)&tSocketClientAddr,(socklen_t *)&iAddrLen);
        
        if(iSocketClient != -1)
        {
            inet_ntop(AF_INET, &tSocketClientAddr.sin_addr, ip, sizeof(ip));
            lcd_safe_print(0, 72, 240, 24, 24, ip, RED);
            msg_cnt = 0;

            // 单客户端处理循环
            while(1)
            {
                memset(ucRecvBuf, 0, sizeof(ucRecvBuf));
                int iRecvLen = recv(iSocketClient, ucRecvBuf, 512, 0);

                if(iRecvLen > 0)
                {
                    // 安全截断
                    if(iRecvLen >= 512)
                        iRecvLen = 511;
                    ucRecvBuf[iRecvLen] = '\0';
                    msg_cnt++;

                    memset(Buf, 0, sizeof(Buf));
                    strncpy(Buf, ucRecvBuf, sizeof(Buf)-1);
                    Buf[sizeof(Buf)-1] = '\0';
                    lcd_safe_print(0, 96, 240, 24, 24, Buf, RED);

                    memset(uc_send_Buf,0,sizeof(uc_send_Buf));
                    snprintf(uc_send_Buf, sizeof(uc_send_Buf)-1, "GetMsg cnt = %d", msg_cnt);
                    send(iSocketClient, uc_send_Buf, strlen(uc_send_Buf), 0);

                    // 发包限流，降低底层锁竞争压力
                    vTaskDelay(pdMS_TO_TICKS(100));
                }
				else if(iRecvLen == 0)
				{
					
					vTaskDelay(pdMS_TO_TICKS(100));
				}
				else
				{
					// iRecvLen == -1：临时拥堵/超时，仅打印提示，不关闭socket
					lcd_safe_print(0, 150, 240, 24, 24, "recv wait...", RED);
					vTaskDelay(pdMS_TO_TICKS(20));
				}
            }
        }
        else
        {
            // accept失败，删除while(1)死循环，短时延时交出CPU，持续重试
            lcd_safe_print(0, 72, 240, 24, 24, "accept retry", RED);
            vTaskDelay(pdMS_TO_TICKS(500));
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
