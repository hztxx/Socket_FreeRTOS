#include <stdio.h>
#include <WinSock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "ws2_32.lib")

#define close   closesocket

#define SERVER_PORT 8888

int main()
{
    WSADATA wsa;
    int iSocketServer;
    struct sockaddr_in tSocketServerAddr;
    struct sockaddr_in tSocketClientAddr;
    int iRet;
    int iAddrLen;
    int msg_cnt=0;
    int iRecvLen;
     char acRecvBuf[1000];

    int iClientNum = -1;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        return -1;
    }

    iSocketServer = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (-1 == iSocketServer)
    {
        printf("socket error!\n");
        return -1;
    }

    tSocketServerAddr.sin_family = AF_INET;
    tSocketServerAddr.sin_port = htons(SERVER_PORT);  /* host to net, short */
    tSocketServerAddr.sin_addr.s_addr = INADDR_ANY;
    memset(tSocketServerAddr.sin_zero, 0, 8);

    iRet = bind(iSocketServer, (const struct sockaddr*)&tSocketServerAddr, sizeof(struct sockaddr));
    if (-1 == iRet)
    {
        printf("bind error!\n");
        return -1;
    }


    while (1)
    {
        iAddrLen = sizeof(struct sockaddr);
        iRecvLen = recvfrom(iSocketServer, acRecvBuf, 999, 0, (struct sockaddr*)&tSocketClientAddr, &iAddrLen);
        if (iRecvLen > 0)
        {
            acRecvBuf[iRecvLen] = '\0';

            char ip[20];
            inet_ntop(AF_INET, &tSocketClientAddr.sin_addr, ip, 20);
            printf("Get Msg From %s : %s\n", ip, acRecvBuf);

            snprintf(acRecvBuf, 999, "GetMsg:%d",msg_cnt++);
            iAddrLen = sizeof(tSocketClientAddr);
            sendto(iSocketServer, acRecvBuf, strlen(acRecvBuf), 0, (struct sockaddr*)&tSocketClientAddr, iAddrLen);

        }
    }

    close(iSocketServer);
    return 0;

}

