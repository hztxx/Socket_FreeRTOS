/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "uart_device.h"
#include "esp8266.h"
#include "at_command.h"
#include "tcp_client_test.h"
#include "tcp_server_test.h"
#include "UDP_test.h"
#include "lcd.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
static UART_Device *pUart =NULL;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */


/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */
	test_init();
	
  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */

  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  //defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  //UDP_task_Create();
  //TCP_cline_task_Create();
  TCP_server_task_Create();
  /* add threads, ... */
  //void tcp_client_test_task(void *arg);
  //xTaskCreate(tcp_client_test_task, "tcp_client_test_task", 1024, NULL, osPriorityNormal, NULL);
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
	pUart  = UART_GetDevice("stm32_dma_uart1");
	if(pUart  != NULL)
	{
		UART_Init(pUart ,115200,8,'N',1);
	}
	
    char recv_byte;
    char line_buf[128];          // �л�����
    int line_len = 0;
    const int MAX_LEN = sizeof(line_buf) - 1;

  /* Infinite loop */
  for(;;)
  {
	if (UART_Recv(pUart, (uint8_t*)&recv_byte, portMAX_DELAY) == 0)
	{
		// �յ����л�س� -> ��ʾһ�н���
		if (recv_byte == '\n' || recv_byte == '\r')
		{
			if (line_len > 0)
			{
				line_buf[line_len] = '\0';          // ����ַ���������
				lcd_show_string(0, 0, 240, 24, 24,line_buf,RED);
				line_len = 0;                       // ��ջ�����׼����һ��
			}
		}
		else
		{
			// ��ͨ�ַ������뻺��������ֹ�����
			if (line_len < MAX_LEN)
			{
				line_buf[line_len++] = recv_byte;
			}
			else
			{
				// ������������ǿ����ʾ��ǰ���ݲ����
				line_buf[line_len] = '\0';
				lcd_show_string(0, 0, 240, 24, 24,line_buf,RED);
				line_len = 0;
			}
		}
	}
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

