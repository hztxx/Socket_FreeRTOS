#include <uart_device.h>
#include "at_device.h"
#include "at_socket.h"
#include "at_command.h"
#include <stdio.h>
#include <string.h>
#include "tcp_client_test.h"
#include "lcd.h"
#include "esp8266.h"
PAT_Device get_at_device(void);

static AT_Device g_esp8266_device = {
    .name = "esp8266",
};

static PAT_Socket get_socket_for_hw_socket(int hw_socket)
{
    PAT_Device ptDev = get_at_device();

    for (int i = 0; i < AT_DEVICE_SOCKETS_NUM; i++) {
        if (ptDev->sockets[i].used && (int)ptDev->sockets[i].user_data == hw_socket) {
            return &ptDev->sockets[i];
        }
    }
    
    return NULL;
}
static void esp8266_recv_packet(PAT_Device ptDev)
{
    struct UART_Device *ptUARTDev = ptDev->ptUARTDev;
    uint8_t data;
    int hw_socket = 0;
    int len = 0;
	int total_len = 0;
    int state = 0; // 0:等待hw_socket, 1:等待len, 2:读取数据
    int received = 0;
    PAT_Socket ptSocket = NULL;

    // +IPD,<link id>,<len>:<data>
    while (1) {
        // 1. 读取串口数据
        if (0 !=  UART_Recv(ptUARTDev, &data, portMAX_DELAY)) {
            return;
        }

        switch (state) {
        case 0: // 解析hw_socket
            if (data == ',') {
                state = 1; // 切换到解析len状态

                // 根据hw_socket找到对应的PAT_Socket
                ptSocket = get_socket_for_hw_socket(hw_socket);
                if (!ptSocket) {
                    //return; // 找不到对应的socket
                }

                continue;
            }
            if (data >= '0' && data <= '9') {
                hw_socket = hw_socket * 10 + (data - '0');
            }
            break;
            
        case 1: // 解析len
            if (data == ':') {
                state = 2; // 切换到读取数据状态   
				total_len =len;				
                continue;
            }
            if (data >= '0' && data <= '9') {
                len = len * 10 + (data - '0');
            }
            break;
            
        case 2: // 读取数据
            if (received < len) {
                if (ptSocket)
                    xQueueSend(ptSocket->recv_queue, &data, 0);
            }
            received++;
            if (received >= total_len) {                
                // 释放信号量通知有新数据
                if (ptSocket)
                    xSemaphoreGive(ptSocket->at_packet_sem);
                return;
            }
            break;
        }
    }
}

static void esp8266_parser(void *arg)
{
    PAT_Device ptDev = (PAT_Device)arg;
    struct UART_Device *ptUARTDev = ptDev->ptUARTDev;
    uint8_t data;
    // 【优化】把缓冲区移到静态区，彻底杜绝栈溢出
    uint8_t line[AT_RECV_BUF_SIZE+1];
    int32_t len = 0;
	memset(line,0,sizeof(line));

    while (1) {
        // 1. 读取串口数据
         if (0 != UART_Recv(ptUARTDev, &data, portMAX_DELAY)) {
            continue;
        }
        
        if (len >= AT_RECV_BUF_SIZE-1) {
            len = 0;
			memset(line, 0, sizeof(line));
        }
		line[len++] = data;
        line[len] = '\0';

        // 2. 解析是否为"网络数据"
        if (strstr((const char *)line, "+IPD,")) {
            esp8266_recv_packet(ptDev);
            len = 0;
			memset(line,0,sizeof(line));
            continue;
        }

        // 3. 处理AT命令响应数据
        if (data == '\n') {  // 检测到换行符
            if (ptDev->resp_line_counts < AT_RESP_MAX_LINE) {
//				 size_t copy_len = len + 1;
//                // 核心修复：限制拷贝长度，绝对不能超出接收缓冲区大小
//                if(copy_len > AT_RESP_BUF_SIZE)
//                {
//                    copy_len = AT_RESP_BUF_SIZE - 1;
//                }
				memset(ptDev->resp[ptDev->resp_line_counts],0,AT_RESP_BUF_SIZE);
				// 保存当前行到resp数组
                memcpy(ptDev->resp[ptDev->resp_line_counts], line, len+1);/* 每行后面的'\0'也被记录了 */
                
               ptDev->resp_len[ptDev->resp_line_counts] = len+1;
               ptDev->resp_line_counts ++;
            }
            len = 0;
//			memset(line, 0, sizeof(line));
//			continue; // 换行处理完毕，直接跳过后续结束符判断，避免重复执行
        }

        // 4. 检测结束标志
        if (strstr((const char *)line, "OK\r\n") || strstr((const char *)line, "ERROR\r\n")) {
            if (strstr((const char *)line, "OK\r\n")) {
                ptDev->resp_status = AT_RESP_OK;
            } else {
                ptDev->resp_status = AT_RESP_ERROR;
            }
            // 释放信号量通知命令完成
            xSemaphoreGive(ptDev->at_resp_sem);
            len = 0;
			memset(line,0,sizeof(line));
        }
		    
//        UBaseType_t free_words = uxTaskGetStackHighWaterMark(NULL);
//		char displayBuf[64];
//		snprintf(displayBuf, sizeof(displayBuf),"%lu",free_words);
//		lcd_safe_print(0, 72, 240, 24, 24, displayBuf, RED);
    }
}
static uint8_t esp_init_flag = 0;
int esp8266_init(char *uart_dev)
{ 
	
	 if(esp_init_flag != 0)
    {
        return 0; // 已经初始化，直接退出
    }
	// 新增：结构体全部清零
	 memset(&g_esp8266_device, 0, sizeof(AT_Device));

	// 复位ESP8266
	HAL_GPIO_WritePin(AT_RST_GPIO_Port,AT_RST_Pin,0);
    vTaskDelay(500);
	HAL_GPIO_WritePin(AT_RST_GPIO_Port,AT_RST_Pin,1);
    vTaskDelay(2000);
	
    g_esp8266_device.ptUARTDev = UART_GetDevice(uart_dev);

    if (g_esp8266_device.ptUARTDev == NULL) {
        return -1;
    }
    
        if (UART_Init(g_esp8266_device.ptUARTDev, 115200, 8, 'N', 1) != 0) {
        return -1;
    }

    // 初始化mutex
    g_esp8266_device.at_lock = xSemaphoreCreateMutex();
    if (g_esp8266_device.at_lock == NULL) {
        return -1;
    }
    
    // 初始化semaphore
    g_esp8266_device.at_resp_sem = xSemaphoreCreateBinary();
    if (g_esp8266_device.at_resp_sem == NULL) {
        vSemaphoreDelete(g_esp8266_device.at_lock);
        return -1;
    }
    
    // 创建后台任务
    BaseType_t ret = xTaskCreate(esp8266_parser, "esp8266_parser", AT_PARSER_TASK_STACK, &g_esp8266_device, (osPriorityAboveNormal + 1), NULL);
    if (ret != pdPASS)
	{
		// 任务创建失败，必须释放前面创建的内核对象，防止内存泄漏
        vSemaphoreDelete(g_esp8266_device.at_resp_sem);
        vSemaphoreDelete(g_esp8266_device.at_lock);
		return -1;
	}
        
    
    // 复位ESP8266
    //at_exec_cmd(&g_esp8266_device,(int8_t *)"AT+RST\r\n", NULL, 0, NULL, AT_TIMEOUT);

    // 关闭回显
    at_exec_cmd(&g_esp8266_device,(int8_t *)"ATE0\r\n", NULL, 0, NULL, AT_TIMEOUT);
	
    esp_init_flag = 1;

    return 0;
}


PAT_Device get_at_device(void)
{
    return &g_esp8266_device;
}

int esp8266_connect_ap(char *ssid, char *passwd)
{
    PAT_Device ptDev = get_at_device();
    int8_t cmd[128];
	int ret;
    // 1. 设置WiFi模式为STA
	while(1)
	{
		ret = at_exec_cmd(ptDev, (int8_t *)"AT+CWMODE=1\r\n", NULL, 0, NULL, AT_TIMEOUT);
		if(ret == 0)
		{
			break; // 返回0，执行成功，退出循环
		}
		
	}
    // 2. 连接AP
    if (passwd) {
        snprintf((char *)cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, passwd);
    } else {
        snprintf((char *)cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"\"\r\n", ssid);
    }
    while(1)
	{
		ret =at_exec_cmd(ptDev, cmd, NULL, 0, NULL, 10000);
		if(ret == 0)
		{
			break; // 返回0，执行成功，退出循环
		}
	}
    // 3. 查询IP地址(可选)
    if (at_exec_cmd(ptDev, (int8_t *)"AT+CIFSR\r\n", NULL, 0, NULL, AT_TIMEOUT)) {
        return 1;
    }
	// 4.查询 ESP8266 AT 固件版本信息(可选)
    if(at_exec_cmd(ptDev,(int8_t *)"AT+GMR\r\n", NULL, 0, NULL, AT_TIMEOUT))
    {
        return 2;
    }
    while(1)
	{
		ret =at_exec_cmd(ptDev, (int8_t *)"AT+CIPMUX=1\r\n", NULL, 0, NULL, AT_TIMEOUT);
		if(ret == 0)
		{
			break; // 返回0，执行成功，退出循环
		}
	}
    return 0;
}

int esp8266_socket(int domain, int type, int protocol)
{
    int i;
    //
    if(protocol==0)
    {
        for(i = 0; i < AT_DEVICE_SOCKETS_NUM; i++)
        {
            if(g_esp8266_device.sockets[i].used == 0)
            {
                break;
            }
        }
        //
        if(i >= AT_DEVICE_SOCKETS_NUM)
        {
            return -1;  // 没有可用的socket
        }
    }
    else
    {
        i=AT_DEVICE_SOCKETS_NUM;
    }
    //
    AT_Socket *pSock = &g_esp8266_device.sockets[i];
	// 仅重置业务标记，不整块memset杜绝越界覆盖lcdMutex
    pSock->used = 0;
    pSock->type = 0;
    pSock->at_socket_open_flag = 0;
    pSock->at_socket_server_flag = 0;
    pSock->user_data = NULL;

    // 清零IPv4地址（结构体已改成sockaddr_in）
	struct sockaddr_in *pLocalAddr = (struct sockaddr_in *)&pSock->local;
	memset(pLocalAddr, 0, sizeof(struct sockaddr_in));
	struct sockaddr_in *pRemoteAddr = (struct sockaddr_in *)&pSock->remote;
	memset(pRemoteAddr, 0, sizeof(struct sockaddr_in));
    //
    pSock->user_data=((void *)0xef);
    pSock->used = 1;
    pSock->type = type;
    pSock->at_socket_open_flag=0;
    // 其他初始化...
    if(g_esp8266_device.sockets[i].at_send_lock == NULL)
    {
        g_esp8266_device.sockets[i].at_send_lock = xSemaphoreCreateMutex();
        if(g_esp8266_device.sockets[i].at_send_lock == NULL)
        {
            return -1;
        }
    }
    //
    if(protocol==0)
    {
        if(g_esp8266_device.sockets[i].at_packet_sem == NULL)
        {
            g_esp8266_device.sockets[i].at_packet_sem = xSemaphoreCreateCounting(100,0);
            if(g_esp8266_device.sockets[i].at_packet_sem == NULL)
            {
                return -1;
            }
        }
        // 创建接收队列
        if(g_esp8266_device.sockets[i].recv_queue == NULL)
        {
            g_esp8266_device.sockets[i].recv_queue = xQueueCreate(AT_RECV_BUF_SIZE, sizeof(uint8_t*)); // 假设队列大小为10，存储uint8_t指针

            if(g_esp8266_device.sockets[i].recv_queue ==NULL)
            {
                return -1;
            }
        }
    }

    return i;  // 返回socket索引
}


int esp8266_closesocket(int socket)
{
    PAT_Device ptDev = get_at_device();

    PAT_Socket ptSocket = &ptDev->sockets[socket];	

    int hw_socket = (int)ptSocket->user_data;

    char cmd[64];
    sprintf(cmd, "AT+CIPCLOSE=%d", hw_socket);

    if (at_exec_cmd(ptDev, cmd, NULL, 0, NULL, AT_TIMEOUT))
        return -1;    
    
    ptSocket->used = 0;    
}

int esp8266_bind(int socket, const struct sockaddr *name, socklen_t namelen)
{
	if (name == NULL || namelen < sizeof(struct sockaddr_in)) {
        return -1;  // 参数无效
    }
    PAT_Device ptDev = get_at_device();
	if((socket <0)||(socket > AT_DEVICE_SOCKETS_NUM))
    {
        return -1;
    }
    PAT_Socket ptSocket = &ptDev->sockets[socket];	
   if (ptSocket->used != 1) {
        return -1;  // socket未创建
    }

    xSemaphoreTake(ptSocket->at_send_lock, portMAX_DELAY);
    memcpy(&ptSocket->local, name, sizeof(struct sockaddr_in));
	xSemaphoreGive(ptSocket->at_send_lock);
    return 0;
}
int esp8266_listen(int socket, int backlog)
{
    PAT_Device ptDev = get_at_device();
	if((socket <0)||(socket > AT_DEVICE_SOCKETS_NUM))
    {
        return -1;
    }
    PAT_Socket ptSocket = &ptDev->sockets[socket];
    // 获得锁
    xSemaphoreTake(ptSocket->at_send_lock, portMAX_DELAY);
	// 执行: AT+CIPMUX=1  使能多连接
    int8_t *cmd = (int8_t *)"AT+CIPMUX=1\r\n";
    if(at_exec_cmd(ptDev, cmd, NULL, 0, NULL, AT_TIMEOUT))
    {
        return -1;
    }

    // 执行: AT+CIPSERVERMAXCONN=4  允许多少个连接
    //cmd = (int8_t *)"AT+CIPSERVERMAXCONN=4\r\n";
    //at_exec_cmd(ptDev, cmd, NULL, 0, NULL, AT_TIMEOUT);

    // 执行: AT+CIPSERVER=1,888  建立服务器监听端口
    int8_t cmdbuf[128];
    struct sockaddr_in *ptAddr = (struct sockaddr_in *)&ptSocket->local;
    uint16_t port = ntohs(ptAddr->sin_port);
    snprintf((char *)cmdbuf, sizeof(cmdbuf), "AT+CIPSERVER=1,%d\r\n", port);
    if(at_exec_cmd(ptDev, cmdbuf, NULL, 0, NULL, AT_TIMEOUT))
    {
        // 释放锁
        xSemaphoreGive(ptSocket->at_send_lock);
        return -1;
    }
    // 释放锁
    xSemaphoreGive(ptSocket->at_send_lock);
    return 0;
}

//int esp8266_accept(int socket, struct sockaddr *name, socklen_t *namelen)
//{
//    PAT_Device ptDev = get_at_device();
//    //
//    if((socket <0)||(socket > AT_DEVICE_SOCKETS_NUM))
//    {
//        return -1;
//    }
//    //
//    PAT_Socket ptSocket = &ptDev->sockets[socket];
//    // 获得锁
//    xSemaphoreTake(ptSocket->at_send_lock, portMAX_DELAY);
//    //
//    struct sockaddr_in *ptAddr = (struct sockaddr_in *)&ptSocket->local;
//    //
//    uint16_t server_port = ntohs(ptAddr->sin_port);
//    // 执行: AT+CIPSTATUS 查询网络连接信息
//    int8_t *cmd = (int8_t *)"AT+CIPSTATUS\r\n";
//	while(1)
//	{					
//		lcd_safe_print(0, 130, 240, 24, 24,"wait client", RED);
//		if(at_exec_cmd(ptDev, cmd, NULL, 0, NULL, AT_TIMEOUT))
//		{
//			// 释放锁
//			xSemaphoreGive(ptSocket->at_send_lock);
//			return -1;
//		}
//		// 解析返回数据
//		// STATUS:<stat>
//		// +CIPSTATUS:<link	ID>,<type>,<remote	IP>,<remote	port>,<local port>,<tetype>
//		if(ptDev->resp_line_counts >= 2)
//		{
//			for(int i = 1; ((i < ptDev->resp_line_counts)&&(i<AT_RESP_MAX_LINE)); i++)     // 至少有一行数据
//			{
//				// 解析第一行数据(跳过STATUS行)
//				uint8_t *line = ptDev->resp[i];  /* 这里要定位到第n行(每行以'\0'结尾) */
//				//
//				if(strstr((const char *)line, "+CIPSTATUS:") == (char *)line)
//				{
//					int hw_socket;
//					uint16_t recv_socket=0;
//					char type[10]={0};
//					char remote_ip[32+1]={0};
//					uint16_t  remote_ip_len=0;
//					uint16_t remote_port;
//					uint16_t local_port;
//					int tetype;

//					// 解析格式: +CIPSTATUS:<link ID>,<type>,<remote IP>,<remote port>,<local port>,<tetype>
//					int parsed = sscanf((const char *)line, "+CIPSTATUS:%hu,%9[^,],\"%31[^,],%hu,%hu,%d",
//										(uint16_t *)&recv_socket, type, remote_ip, &remote_port, &local_port, &tetype);

//					if(parsed == 6)
//					{
//						//
//						hw_socket =recv_socket;
//						//
//						if(get_socket_for_hw_socket(hw_socket) != NULL) //这个地方有问题
//						{
//							continue;
//						}
//						//
//						if(local_port != server_port)
//						{
//							continue;
//						}
//						// 填充sockaddr结构
//						struct sockaddr_in *addr = (struct sockaddr_in *)name;
//						addr->sin_family = AF_INET;
//						addr->sin_port = htons(remote_port);
//						//
//						remote_ip_len = strlen(remote_ip);
//						//
//						if(remote_ip_len <=32)
//						{
//							remote_ip[remote_ip_len-1] =0;
//							remote_ip[remote_ip_len] =0;
//						}
//						//
//						inet_pton(AF_INET, remote_ip, &addr->sin_addr);

//						if(namelen)
//						{
//							*namelen = sizeof(struct sockaddr_in);
//						}

//						// 分配设置socket结构体
//						int sw_socket = esp8266_socket(AF_INET, SOCK_STREAM, 0);
//						//
//						if((sw_socket <0)||(sw_socket > AT_DEVICE_SOCKETS_NUM))
//						{
//							return -1;
//						}
//						//
//						PAT_Socket ptSocket = &ptDev->sockets[sw_socket];
//						//
//						ptSocket->user_data = ((void *)hw_socket);
//						//
//						ptSocket->remote =(*((struct sockaddr*)addr));
//						//
//						ptSocket->at_socket_open_flag=1;
//						//
//						addr = (struct sockaddr_in *)&ptSocket->local;
//						//
//						addr->sin_family = AF_INET;  
//						addr->sin_port = htons(local_port);
//						// 释放锁
//						xSemaphoreGive(ptSocket->at_send_lock);
//						//
//						at_reset_resp(ptDev);
//						lcd_safe_print(0, 130, 240, 24, 24,"client ok!! ", RED);
//						return sw_socket;  // 返回链接ID作为socket描述符
//					}
//				}
//			}
//			}
//		}
//}
#define ACCEPT_LOCK_WAIT_TICK pdMS_TO_TICKS(100)
#define ACCEPT_WAIT_CLIENT_TICK pdMS_TO_TICKS(1000)
int esp8266_accept(int socket, struct sockaddr *name, socklen_t *namelen)
{
    PAT_Device ptDev = get_at_device();
    // 参数校验，不碰锁，提前返回
    if((socket < 0) || (socket >= AT_DEVICE_SOCKETS_NUM))
    {
        return -1;
    }

    PAT_Socket ptServerSock = &ptDev->sockets[socket];
    struct sockaddr_in *ptAddr = (struct sockaddr_in *)&ptServerSock->local;
    uint16_t server_port = ntohs(ptAddr->sin_port);
    int8_t *cmd = (int8_t *)"AT+CIPSTATUS\r\n";
    int ret = -1;

    while(1)
    {
        lcd_safe_print(0, 130, 240, 24, 24,"wait client", RED);
        // 等待客户端时释放锁，交出CPU，不阻塞send/recv
        vTaskDelay(ACCEPT_WAIT_CLIENT_TICK);

        // 仅查询AT指令时短暂拿锁，带100ms超时，不永久死等
        if(xSemaphoreTake(ptServerSock->at_send_lock, ACCEPT_LOCK_WAIT_TICK) != pdTRUE)
        {
            at_reset_resp(ptDev);
            continue;
        }

        // 下发AT查询
        if(at_exec_cmd(ptDev, cmd, NULL, 0, NULL, AT_TIMEOUT) != 0)
        {
            xSemaphoreGive(ptServerSock->at_send_lock);
            at_reset_resp(ptDev);
            continue;
        }

        // 解析响应行
        if(ptDev->resp_line_counts >= 2)
        {
            for(int i = 1; ((i < ptDev->resp_line_counts) && (i < AT_RESP_MAX_LINE)); i++)
            {
                uint8_t *line = ptDev->resp[i];
                if(strstr((const char *)line, "+CIPSTATUS:") != (char *)line)
                    continue;

                uint16_t recv_socket = 0;
                char type[10] = {0};
                char remote_ip[33] = {0};
                uint16_t remote_port = 0, local_port = 0;
                int tetype = 0;

                // 修复sscanf引号匹配BUG，正确截取双引号内IP
                int parsed = sscanf((const char *)line,
                    "+CIPSTATUS:%hu,%9[^,],\"%31[^\"]\",%hu,%hu,%d",
                    &recv_socket, type, remote_ip, &remote_port, &local_port, &tetype);

                if(parsed != 6)
                    continue;
                // 跳过已绑定硬件socket的连接
                if(get_socket_for_hw_socket((uintptr_t)recv_socket) != NULL)
                    continue;
                // 不是当前服务端口，跳过
                if(local_port != server_port)
                    continue;

                // 填充客户端地址
                struct sockaddr_in *addr = (struct sockaddr_in *)name;
                memset(addr, 0, sizeof(struct sockaddr_in));
                addr->sin_family = AF_INET;
                addr->sin_port = htons(remote_port);
                inet_pton(AF_INET, remote_ip, &addr->sin_addr);
                if(namelen != NULL)
                    *namelen = sizeof(struct sockaddr_in);

                // 分配新软件socket
                int sw_socket = esp8266_socket(AF_INET, SOCK_STREAM, 0);
                if(sw_socket >= 0 && sw_socket < AT_DEVICE_SOCKETS_NUM)
                {
                    PAT_Socket ptClientSock = &ptDev->sockets[sw_socket];
                    ptClientSock->user_data = (void*)(uintptr_t)recv_socket;
                    memcpy(&ptClientSock->remote, addr, sizeof(struct sockaddr_in));
                    ptClientSock->at_socket_open_flag = 1;

                    struct sockaddr_in *local_addr = (struct sockaddr_in *)&ptClientSock->local;
                    local_addr->sin_family = AF_INET;
                    local_addr->sin_port = htons(local_port);

                    ret = sw_socket;
                    lcd_safe_print(0, 130, 240, 24, 24,"client ok!! ", RED);
                }
                break;
            }
        }

        // 统一出口释放锁，所有分支100%不会漏释放
        xSemaphoreGive(ptServerSock->at_send_lock);
        at_reset_resp(ptDev);

        // 找到合法客户端，退出循环返回socket
        if(ret != -1)
        {
            return ret;
        }
    }
}
static int get_unused_hw_socket(void)
{
    PAT_Device ptDev = get_at_device();
    int used_hw_sockets[AT_DEVICE_SOCKETS_NUM] = {0}; // ESP8266最多支持5个硬件socket(0~4)
    
    // 1. 遍历所有已用socket，记录已占用的hw_socket
    for (int i = 0; i < AT_DEVICE_SOCKETS_NUM; i++) {
        if (ptDev->sockets[i].used) {
            int hw_socket = (int)ptDev->sockets[i].user_data;
            if (hw_socket >= 0 && hw_socket < AT_DEVICE_SOCKETS_NUM) {
                used_hw_sockets[hw_socket] = 1;
            }
        }
    }
    
    // 2. 从0~4中找出第一个未使用的hw_socket
    for (int i = 0; i < AT_DEVICE_SOCKETS_NUM; i++) {
        if (used_hw_sockets[i] == 0) {
            return i;
        }
    }
    
    return -1; // 没有可用的hw_socket
}

int esp8266_connect(int socket, const struct sockaddr *name, socklen_t namelen)
{
    PAT_Device ptDev = get_at_device();
	if((socket <0)||(socket > AT_DEVICE_SOCKETS_NUM))
    {
        return -1;
    }
    PAT_Socket ptSocket = &ptDev->sockets[socket];
	int link_id=0;
	// 获得锁
	xSemaphoreTake(ptSocket->at_send_lock, portMAX_DELAY);
	// AT+CIPSTART=<link ID>,<type>,<remote IP>,<remote port>[,<TCP keep alive>]
    // 1. 找出一个空闲的link ID
    link_id = get_unused_hw_socket();
    if (link_id < 0) {
		xSemaphoreGive(ptSocket->at_send_lock);
        return -1;
    }

    // 2. 构造AT命令
    char cmd[64] = {0};
    char ipstr[16] = {0};
	uint16_t local_port=0;
	
    struct sockaddr_in *paddr = (struct sockaddr_in *)name;
    uint16_t port = ntohs(paddr->sin_port);
    ipaddr_to_ipstr(name, ipstr);

    if (ptSocket->type == SOCK_DGRAM)
	{
        struct sockaddr_in *local = (struct sockaddr_in *)&ptSocket->local;
        //
        local_port = ntohs(local->sin_port);
	}
	ipaddr_to_ipstr(name, (char *)ipstr);
	
	if(ptSocket->type == SOCK_STREAM)
    {
        sprintf((char *)cmd, "AT+CIPSTART=%d,\"%s\",\"%s\",%d\r\n", link_id, "TCP", ipstr, port);
    }
    else
    {
        sprintf((char *)cmd, "AT+CIPSTART=%d,\"%s\",\"%s\",%d,%d\r\n", link_id, "UDP", ipstr, port,local_port);
    }
	lcd_safe_print(0,124,240,24,24,ipstr,RED);
    // 3. 发送AT命令
    if (at_exec_cmd(ptDev, (int8_t *)cmd, NULL, 0, NULL, AT_TIMEOUT)) 
	{
		// 释放锁
        xSemaphoreGive(ptSocket->at_send_lock);
        return -1;
    }
    //
    ptSocket->user_data = ((void *)link_id);//socket id赋值
    //
    ptSocket->at_socket_open_flag=1;
    // 释放锁
    xSemaphoreGive(ptSocket->at_send_lock);
    return 0;
}

int esp8266_sendto(int socket, const void *data, size_t size, int flags, const struct sockaddr *to, socklen_t tolen)
{
    // 对于TCP连接: AT+CIPSEND=<link ID>,<length>
    // 对于UDP:     AT+CIPSEND=[<link ID>,]<length>[,<remote IP>,<remote port>]	

    PAT_Device ptDev = get_at_device();
    PAT_Socket ptSocket = &ptDev->sockets[socket];
	
    uint16_t hw_socket = (uint16_t)ptSocket->user_data;
    
	xSemaphoreTake(ptSocket->at_send_lock, portMAX_DELAY);
	int8_t cmd[64]={0};
	
    if (ptSocket->type == SOCK_STREAM) 
	{
        sprintf((char *)cmd, "AT+CIPSENDEX=%d,%d\r\n", hw_socket, size);
    } 
	else if (ptSocket->type == SOCK_DGRAM && to != NULL) 
	{ 
        char ipstr[16] = {0};
        struct sockaddr_in *paddr = (struct sockaddr_in *)to;
        uint16_t port = ntohs(paddr->sin_port);
        ipaddr_to_ipstr((const struct sockaddr *)paddr, ipstr);

        sprintf((char *)cmd, "AT+CIPSENDEX=%d,%d,\"%s\",%d\r\n", hw_socket, size, ipstr, port);
    } 
	else 
	{
		xSemaphoreGive(ptSocket->at_send_lock);
        return -1;
    }

    // 发送AT命令
	at_exec_cmd(ptDev, cmd, NULL, 0, NULL, AT_TIMEOUT);//不判断是否有错误
	osDelay(30);
    if (at_send_datas(ptDev, (uint8_t *)data, size, AT_TIMEOUT))
	{
		xSemaphoreGive(ptSocket->at_send_lock);
        return -1;
	}
	wait_send_state(ptDev,AT_TIMEOUT);
    // 释放锁
    xSemaphoreGive(ptSocket->at_send_lock);
    return 0;        
}

int esp8266_recvfrom(int socket, void *mem, size_t len, int flags, struct sockaddr *from, socklen_t *fromlen)
{
    PAT_Device ptDev = get_at_device();

    PAT_Socket ptSocket = &ptDev->sockets[socket];
	
    //uint16_t hw_socket = (uint16_t)ptSocket->user_data;
    uint8_t data;
    size_t recv_len = 0;
    uint8_t *pdata = (uint8_t *)mem;

    // 0. 对于UDP,先发起AT命令来连接
    if (ptSocket->type == SOCK_DGRAM && from != NULL) 
	{
		if(ptSocket->at_socket_open_flag==0)
        {
			if (esp8266_connect(socket, from, *fromlen))
			{
				//lcd_safe_print(0, 160, 240, 24, 24, "connet on", RED);
				return -1;
			}
		}
    }

    // 1. 尝试从接收队列读取遗留的数据
    while (xQueueReceive(ptSocket->recv_queue, &data, 0) == pdTRUE) 
	{
		if (recv_len < len)
			{
				pdata[recv_len] = data;
			}
			recv_len++;
        if (recv_len >= len)
            return recv_len;
    }

    if (recv_len > 0)
        return recv_len;

    // 2. 无数据则等待信号量
    if (xSemaphoreTake(ptSocket->at_packet_sem, portMAX_DELAY) != pdTRUE) {
		//lcd_safe_print(0, 160, 240, 24, 24, "at_packet_sem on", RED);
        return -1;
    }

    // 3. 再次尝试从接收队列读取数据
    while (xQueueReceive(ptSocket->recv_queue, &data, 0) == pdTRUE) {
		if(recv_len<len)
		{
			pdata[recv_len] = data;
		}
        recv_len++;
        if (recv_len >= len)
            return recv_len;
    }

    return recv_len;  // 读取失败
}

