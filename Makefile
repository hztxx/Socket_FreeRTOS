# 编译器
CC = gcc
# 目标程序名
TARGET = UDP_client
# 源文件
SRC = UDP_client.c
# 链接 WinSock 库
LIBS = -lws2_32

# 编译规则
$(TARGET): $(SRC)
	$(CC) $(SRC) -o $(TARGET) $(LIBS)

# 清理产物
clean:
	rm -f $(TARGET).exe