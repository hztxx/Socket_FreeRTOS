#include <stdio.h>
#include <WinSock2.h>
#include <ws2tcpip.h>

#pragma comment(lib,"ws2_32.lib")
#define close closesocket

#define SERVER_PORT 8888

int main(int argc, char **argv)
{
    WSADATA wsa;

    int iSocketClient;
    struct sockaddr_in tSocketServerAddr;

    char acSendBuf[1000];
    int iSendLen;
    int iAddrLen;

    if (argc != 2)
    {
        printf("Usage:\n");
        printf("%s <server_ip>\n", argv[0]);
        return -1;
    }

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        return -1;
    }

    iSocketClient = (int)socket(AF_INET, SOCK_DGRAM, 0);

    tSocketServerAddr.sin_family = AF_INET;
    tSocketServerAddr.sin_port = htons(SERVER_PORT);  /* host to net, short */
    int rc = inet_pton(tSocketServerAddr.sin_family, argv[1], &(tSocketServerAddr.sin_addr));
    if (rc <= 0) {
        printf("invalid server_ip\n");
        return -1;
    }
    memset(tSocketServerAddr.sin_zero, 0, 8);

#if 0
    iRet = connect(iSocketClient, (const struct sockaddr*)&tSocketServerAddr, sizeof(struct sockaddr));
    if (-1 == iRet)
    {
        printf("connect error!\n");
        return -1;
    }
#endif

    while (1)
    {
        if (fgets(acSendBuf, 999, stdin))
        {
#if 0
            iSendLen = send(iSocketClient, ucSendBuf, strlen(ucSendBuf), 0);
#else
            iAddrLen = sizeof(struct sockaddr);
            iSendLen = sendto(iSocketClient, acSendBuf, (int)strlen(acSendBuf), 0,
                (const struct sockaddr*)&tSocketServerAddr, iAddrLen);

#endif
            if (iSendLen <= 0)
            {
                close(iSocketClient);
                return -1;
            }
        }
    }

    return 0;

}


