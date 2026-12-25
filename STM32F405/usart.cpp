/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.c
  * @brief   This file provides code for the configuration
  *          of the USART instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2023 STMicroelectronics.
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
#include "usart.h"
#include "stm32f4xx_hal_gpio.h"
#include "label.h"
#include "queue.h"
#include "framework_diag.h"
#include <cstring>

UART& UART::Init(USART_TypeDef* Instance, const uint32_t BaudRate)
{

    const uint32_t saved_basepri = __get_BASEPRI();
    if (!UartQueueHandler) UartQueueHandler = xQueueCreate(1, UART_MAX_LEN);
    if (!tx_mutex) tx_mutex = xSemaphoreCreateMutex();
    if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED)
        __set_BASEPRI(saved_basepri);
    if (!UartQueueHandler || !tx_mutex) FrameworkFail(3, __FILE__, __LINE__);
	huart.Instance = Instance;								//���ô���ͨ��
	huart.Init.BaudRate = BaudRate;							//���ò�����
	huart.Init.WordLength = UART_WORDLENGTH_8B;				//���������ֳ���8λ
	huart.Init.StopBits = UART_STOPBITS_1;					//ֹͣλ�ֳ���1λ
	huart.Init.Parity = UART_PARITY_NONE;					//����żЧ��λ
	huart.Init.Mode = UART_MODE_TX_RX;						//�շ�ģʽ
	huart.Init.HwFlowCtl = UART_HWCONTROL_NONE;				//��Ӳ����
	huart.Init.OverSampling = UART_OVERSAMPLING_16;			//16����������ȥ������

		if (Instance == USART1)
{
    huart.Init.WordLength = UART_WORDLENGTH_9B;
    huart.Init.Parity = UART_PARITY_EVEN;
    huart.Init.StopBits = UART_STOPBITS_1;
}

	if (HAL_UART_Init(&huart) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);									//����HAL���ʼ������
	return *this;
}

UART& UART::DMATxInit(void)
{
    if (!huart.hdmatx) FrameworkFail(7, __FILE__, __LINE__);
	__HAL_DMA_DISABLE(huart.hdmatx);						//�������DMA����
	huart.hdmatx->Instance->PAR = reinterpret_cast<uint32_t>(&huart.Instance->DR);//д��DMA�����ַ
	huart.hdmatx->Instance->M0AR = 0;						//0�Ŵ洢��
	DMAClearAllFlags(huart.hdmatx);
	__HAL_DMA_ENABLE_IT(huart.hdmatx, DMA_IT_TC | DMA_IT_TE | DMA_IT_DME);			//��������DMA����
	SET_BIT(huart.Instance->CR3, USART_CR3_DMAT);			//���ÿ�����3��ʹ��DMA
	return *this;
}


UART& UART::DMARxInit(const uint8_t* buffer, const uint32_t size)
{
    if (!huart.hdmarx || size == 0 || size > UART_MAX_LEN)
        FrameworkFail(7, __FILE__, __LINE__);
    rx_buffer = buffer ? const_cast<uint8_t*>(buffer) : m_uartrx;
    rx_capacity = static_cast<uint16_t>(size);
    __HAL_DMA_DISABLE(huart.hdmarx);
    while (huart.hdmarx->Instance->CR & DMA_SxCR_EN) {}
    huart.hdmarx->Instance->PAR = reinterpret_cast<uint32_t>(&huart.Instance->DR);
    huart.hdmarx->Instance->M0AR = reinterpret_cast<uint32_t>(rx_buffer);
    huart.hdmarx->Instance->NDTR = rx_capacity;
    DMAClearAllFlags(huart.hdmarx);
    __HAL_DMA_ENABLE_IT(huart.hdmarx, DMA_IT_TC | DMA_IT_TE | DMA_IT_DME);
    __HAL_DMA_ENABLE(huart.hdmarx);
    SET_BIT(huart.Instance->CR3, USART_CR3_DMAR);
    __HAL_UART_CLEAR_PEFLAG(&huart);
    __HAL_UART_ENABLE_IT(&huart, UART_IT_IDLE);
    __HAL_UART_ENABLE_IT(&huart, UART_IT_ERR);
    return *this;
}

/*
 * @brief		������������ʼ��
 * @param		*uartHandle		:	���ھ��
*/
void HAL_UART_MspInit(UART_HandleTypeDef* uartHandle)
{
	GPIO_InitTypeDef GPIO_InitStruct{};
	if (uartHandle->Instance == USART1)
	{
		static DMA_HandleTypeDef hdma_rx;
		static DMA_HandleTypeDef hdma_tx;
		/* USART6 clock enable */
		__HAL_RCC_USART1_CLK_ENABLE();
		__HAL_RCC_GPIOA_CLK_ENABLE();

		/**USART6 GPIO Configuration
		PG14     ------> USART6_TX
		PG9     ------> USART6_RX
		*/
		GPIO_InitStruct.Pin = GPIO_PIN_9 | GPIO_PIN_10;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;//���츴�ù���
		GPIO_InitStruct.Pull = GPIO_PULLUP;//����
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
		HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

		/* USART6 DMA Init */
		__HAL_RCC_DMA2_CLK_ENABLE();
		/* USART6_RX Init */
		hdma_rx.Instance = DMA2_Stream2;
		hdma_rx.Init.Channel = DMA_CHANNEL_4;
		hdma_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
		hdma_rx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_rx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_rx.Init.Mode = DMA_NORMAL;
		hdma_rx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_rx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);

		__HAL_LINKDMA(uartHandle, hdmarx, hdma_rx);

		/* USART6_TX Init */
		hdma_tx.Instance = DMA2_Stream7;
		hdma_tx.Init.Channel = DMA_CHANNEL_4;
		hdma_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
		hdma_tx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_tx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_tx.Init.Mode = DMA_NORMAL;
		hdma_tx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_tx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);

		__HAL_LINKDMA(uartHandle, hdmatx, hdma_tx);

		/* USART6 interrupt Init */
		HAL_NVIC_SetPriority(USART1_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(USART1_IRQn);

		/* DMA interrupt init */
		/* DMA2_Stream1_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA2_Stream2_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA2_Stream2_IRQn);
		/* DMA2_Stream6_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA2_Stream7_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA2_Stream7_IRQn);
	}
	if (uartHandle->Instance == USART2)
	{
		static DMA_HandleTypeDef hdma_rx;
		static DMA_HandleTypeDef hdma_tx;
		/* USART6 clock enable */
		__HAL_RCC_USART2_CLK_ENABLE();
		__HAL_RCC_GPIOA_CLK_ENABLE();

		/**USART6 GPIO Configuration
		PG14     ------> USART6_TX
		PG9     ------> USART6_RX
		*/
		GPIO_InitStruct.Pin = GPIO_PIN_2 | GPIO_PIN_3;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_PULLUP;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
		HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

		/* USART6 DMA Init */
		__HAL_RCC_DMA1_CLK_ENABLE();
		/* USART6_RX Init */
		hdma_rx.Instance = DMA1_Stream5;
		hdma_rx.Init.Channel = DMA_CHANNEL_4;
		hdma_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
		hdma_rx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_rx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_rx.Init.Mode = DMA_NORMAL;
		hdma_rx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_rx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);

		__HAL_LINKDMA(uartHandle, hdmarx, hdma_rx);

		/* USART6_TX Init */
		hdma_tx.Instance = DMA1_Stream6;
		hdma_tx.Init.Channel = DMA_CHANNEL_4;
		hdma_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
		hdma_tx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_tx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_tx.Init.Mode = DMA_NORMAL;
		hdma_tx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_tx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);

		__HAL_LINKDMA(uartHandle, hdmatx, hdma_tx);

		/* USART6 interrupt Init */
		HAL_NVIC_SetPriority(USART2_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(USART2_IRQn);//�ж�ʹ�ܣ����յ�8λ���ݾ��ж�һ��

		/* DMA interrupt init */
		/* DMA2_Stream1_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
		/* DMA2_Stream6_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn);
	}
	if (uartHandle->Instance == USART3)
	{
		static DMA_HandleTypeDef hdma_rx;
		static DMA_HandleTypeDef hdma_tx;
		/* USART2 clock enable */
		__HAL_RCC_USART3_CLK_ENABLE();
		__HAL_RCC_GPIOC_CLK_ENABLE();

		/**USART6 GPIO Configuration
		PG14     ------> USART2_TX
		PG9     ------> USART2_RX
		*/
		GPIO_InitStruct.Pin = GPIO_PIN_11 | GPIO_PIN_10;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_PULLUP;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF7_USART3;
		HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

		/* USART2 DMA Init */
		__HAL_RCC_DMA1_CLK_ENABLE();
		/* USART2_RX Init */
		hdma_rx.Instance = DMA1_Stream1;
		hdma_rx.Init.Channel = DMA_CHANNEL_4;
		hdma_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
		hdma_rx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_rx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_rx.Init.Mode = DMA_NORMAL;
		hdma_rx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_rx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);

		__HAL_LINKDMA(uartHandle, hdmarx, hdma_rx);

		/* USART2_TX Init */
		hdma_tx.Instance = DMA1_Stream3;
		hdma_tx.Init.Channel = DMA_CHANNEL_4;
		hdma_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
		hdma_tx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_tx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_tx.Init.Mode = DMA_NORMAL;
		hdma_tx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_tx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);

		__HAL_LINKDMA(uartHandle, hdmatx, hdma_tx);

		/* USART2 interrupt Init */
		HAL_NVIC_SetPriority(USART3_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(USART3_IRQn);

		/* DMA interrupt init */
		/* DMA2_Stream1_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);
		/* DMA2_Stream6_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA1_Stream3_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream3_IRQn);
	}
	if (uartHandle->Instance == UART4)
	{
		static DMA_HandleTypeDef hdma_rx;
		static DMA_HandleTypeDef hdma_tx;
		/* USART1 clock enable */
		__HAL_RCC_UART4_CLK_ENABLE();
		__HAL_RCC_GPIOA_CLK_ENABLE();

		/**USART1 GPIO Configuration
		PA0     ------> UART4_TX
		PA1     ------> UART4_RX
		*/
		GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_PULLUP;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF8_UART4;
		HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

		/* USART1 DMA Init */
		__HAL_RCC_DMA1_CLK_ENABLE();
		/* USART1_RX Init */
		hdma_rx.Instance = DMA1_Stream2;
		hdma_rx.Init.Channel = DMA_CHANNEL_4;
		hdma_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
		hdma_rx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_rx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_rx.Init.Mode = DMA_NORMAL;
		hdma_rx.Init.Priority = DMA_PRIORITY_VERY_HIGH;
		hdma_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_rx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);

		__HAL_LINKDMA(uartHandle, hdmarx, hdma_rx);
		/* USART1_TX Init */
		hdma_tx.Instance = DMA1_Stream4;
		hdma_tx.Init.Channel = DMA_CHANNEL_4;
		hdma_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
		hdma_tx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_tx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_tx.Init.Mode = DMA_NORMAL;
		hdma_tx.Init.Priority = DMA_PRIORITY_VERY_HIGH;
		hdma_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_tx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);
		__HAL_LINKDMA(uartHandle, hdmatx, hdma_tx);

		/* USART1 interrupt Init */
		HAL_NVIC_SetPriority(UART4_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(UART4_IRQn);

		/* DMA interrupt init */
		/* DMA2_Stream2_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA1_Stream2_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream2_IRQn);
		/* DMA2_Stream7_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA1_Stream4_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream4_IRQn);
	}
	if (uartHandle->Instance == UART5)
	{
		static DMA_HandleTypeDef hdma_rx;
		static DMA_HandleTypeDef hdma_tx;

		__HAL_RCC_UART5_CLK_ENABLE();
		__HAL_RCC_GPIOC_CLK_ENABLE();
		__HAL_RCC_GPIOD_CLK_ENABLE();

		GPIO_InitStruct.Pin = GPIO_PIN_12;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_PULLUP;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF8_UART5;
		HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

		GPIO_InitTypeDef GPIO_InitStruct2{};
		GPIO_InitStruct2.Pin = GPIO_PIN_2;
		GPIO_InitStruct2.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct2.Pull = GPIO_PULLUP;
		GPIO_InitStruct2.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct2.Alternate = GPIO_AF8_UART5;
		HAL_GPIO_Init(GPIOD, &GPIO_InitStruct2);
		/* USART2 DMA Init */
		__HAL_RCC_DMA1_CLK_ENABLE();
		/* USART2_RX Init */
		hdma_rx.Instance = DMA1_Stream0;
		hdma_rx.Init.Channel = DMA_CHANNEL_4;
		hdma_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
		hdma_rx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_rx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_rx.Init.Mode = DMA_NORMAL;
		hdma_rx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_rx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);
		__HAL_LINKDMA(uartHandle, hdmarx, hdma_rx);
		/* USART2_TX Init */
		hdma_tx.Instance = DMA1_Stream7;
		hdma_tx.Init.Channel = DMA_CHANNEL_4;
		hdma_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
		hdma_tx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_tx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_tx.Init.Mode = DMA_NORMAL;
		hdma_tx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_tx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);
		__HAL_LINKDMA(uartHandle, hdmatx, hdma_tx);
		/* USART2 interrupt Init */
		HAL_NVIC_SetPriority(UART5_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(UART5_IRQn);
		/* DMA interrupt init */
		/* DMA2_Stream1_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA1_Stream0_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream0_IRQn);
		/* DMA2_Stream6_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA1_Stream7_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream7_IRQn);
	}
	if (uartHandle->Instance == USART6)
	{
		static DMA_HandleTypeDef hdma_rx;
		static DMA_HandleTypeDef hdma_tx;
		/* USART1 clock enable */
		__HAL_RCC_USART6_CLK_ENABLE();
		__HAL_RCC_GPIOC_CLK_ENABLE();

		/**USART1 GPIO Configuration
		PC6     ------> USART6_TX
		PC7     ------> USART6_RX
		*/
		GPIO_InitStruct.Pin = GPIO_PIN_6 | GPIO_PIN_7;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_PULLUP;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF8_USART6;
		HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

		/* USART6 DMA Init */
		__HAL_RCC_DMA2_CLK_ENABLE();
		/* USART6_RX Init */
		hdma_rx.Instance = DMA2_Stream1;
		hdma_rx.Init.Channel = DMA_CHANNEL_5;
		hdma_rx.Init.Direction = DMA_PERIPH_TO_MEMORY;
		hdma_rx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_rx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_rx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_rx.Init.Mode = DMA_NORMAL;
		hdma_rx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_rx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_rx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);

		__HAL_LINKDMA(uartHandle, hdmarx, hdma_rx);
		/* USART6_TX Init */
		hdma_tx.Instance = DMA2_Stream6;
		hdma_tx.Init.Channel = DMA_CHANNEL_5;
		hdma_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
		hdma_tx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_tx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
		hdma_tx.Init.MemDataAlignment = DMA_MDATAALIGN_BYTE;
		hdma_tx.Init.Mode = DMA_NORMAL;
		hdma_tx.Init.Priority = DMA_PRIORITY_LOW;
		hdma_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		if (HAL_DMA_Init(&hdma_tx) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);
		__HAL_LINKDMA(uartHandle, hdmatx, hdma_tx);

		/* USART1 interrupt Init */
		HAL_NVIC_SetPriority(USART6_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(USART6_IRQn);

		/* DMA interrupt init */
		/* DMA2_Stream2_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA2_Stream1_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA2_Stream1_IRQn);
		/* DMA2_Stream7_IRQn interrupt configuration */
		HAL_NVIC_SetPriority(DMA2_Stream6_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(DMA2_Stream6_IRQn);
	}
}

void UART::CommitRx(bool discard)
{
    if (!huart.hdmarx) return;
    __HAL_DMA_DISABLE(huart.hdmarx);
    while (huart.hdmarx->Instance->CR & DMA_SxCR_EN) {}
    const uint32_t remaining = __HAL_DMA_GET_COUNTER(huart.hdmarx);
    const uint16_t length = remaining <= rx_capacity ? rx_capacity - remaining : 0;
    if (remaining > rx_capacity) { discard = true; ++rx_errors; }
    BaseType_t wake = pdFALSE;
    // FreeRTOS port interrupt-priority validation is initialized by the scheduler.
    if (!discard && length && UartQueueHandler &&
        xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
    {
        uint8_t payload[UART_MAX_LEN] = {};
        memcpy(payload, rx_buffer, length);
        if (!xQueueIsQueueEmptyFromISR(UartQueueHandler)) ++rx_overwrites;
        dataDmaNum = length;
        updateFlag = true;
        pd_Rx = xQueueOverwriteFromISR(UartQueueHandler, payload, &wake);
    }
    DMAClearAllFlags(huart.hdmarx);
    __HAL_DMA_SET_COUNTER(huart.hdmarx, rx_capacity);
    SET_BIT(huart.Instance->CR3, USART_CR3_DMAR);
    __HAL_DMA_ENABLE(huart.hdmarx);
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED)
        portYIELD_FROM_ISR(wake);
}
bool UART::Receive(uint8_t* data, uint16_t& length)
{
    if (!data || !UartQueueHandler) return false;
    // Pair the legacy payload with its length without an ISR overwriting it.
    taskENTER_CRITICAL();
    const bool received = xQueueReceive(UartQueueHandler, data, 0) == pdTRUE;
    if (received) { length = dataDmaNum; updateFlag = false; }
    taskEXIT_CRITICAL();
    return received;
}
void UART::OnUARTITHandler()
{
    if (!huart.Instance) return;
    const uint32_t status = huart.Instance->SR;
    if (status & (USART_SR_ORE | USART_SR_FE | USART_SR_NE | USART_SR_PE))
    {
        __HAL_UART_CLEAR_PEFLAG(&huart);
        ++rx_errors;
        CommitRx(true);
    }
    else if ((status & USART_SR_IDLE) &&
             __HAL_UART_GET_IT_SOURCE(&huart, UART_IT_IDLE))
    {
        __HAL_UART_CLEAR_IDLEFLAG(&huart);
        CommitRx();
    }
    HAL_UART_IRQHandler(&huart);
}
void UART::OnDMARxITHandler()
{
    auto* dma = huart.hdmarx;
    if (!dma) return;
    const bool error = __HAL_DMA_GET_FLAG(dma, __HAL_DMA_GET_TE_FLAG_INDEX(dma)) ||
                       __HAL_DMA_GET_FLAG(dma, __HAL_DMA_GET_DME_FLAG_INDEX(dma));
    const bool full = __HAL_DMA_GET_FLAG(dma, __HAL_DMA_GET_TC_FLAG_INDEX(dma));
    if (error || full)
    {
        if (error) ++rx_errors;
        CommitRx(error);
    }
}
void UART::OnDMAITHandler()
{
    auto* dma = huart.hdmatx;
    if (!dma) return;
    if (__HAL_DMA_GET_FLAG(dma, __HAL_DMA_GET_TE_FLAG_INDEX(dma)) ||
        __HAL_DMA_GET_FLAG(dma, __HAL_DMA_GET_DME_FLAG_INDEX(dma))) ++tx_errors;
    DMAClearAllFlags(dma);
    __HAL_DMA_DISABLE(dma);
    tx_busy = false;
}
extern "C" void USART1_IRQHandler() { uart1.OnUARTITHandler(); }
extern "C" void USART2_IRQHandler() { uart2.OnUARTITHandler(); }
extern "C" void USART3_IRQHandler() { uart3.OnUARTITHandler(); }
extern "C" void UART4_IRQHandler() { uart4.OnUARTITHandler(); }
extern "C" void UART5_IRQHandler() { uart5.OnUARTITHandler(); }
extern "C" void USART6_IRQHandler() { uart6.OnUARTITHandler(); }
extern "C" void DMA1_Stream0_IRQHandler() { uart5.OnDMARxITHandler(); }
extern "C" void DMA1_Stream1_IRQHandler() { uart3.OnDMARxITHandler(); }
extern "C" void DMA1_Stream2_IRQHandler() { uart4.OnDMARxITHandler(); }
extern "C" void DMA1_Stream3_IRQHandler() { uart3.OnDMAITHandler(); }
extern "C" void DMA1_Stream4_IRQHandler() { uart4.OnDMAITHandler(); }
extern "C" void DMA1_Stream5_IRQHandler() { uart2.OnDMARxITHandler(); }
extern "C" void DMA1_Stream6_IRQHandler() { uart2.OnDMAITHandler(); }
extern "C" void DMA1_Stream7_IRQHandler() { uart5.OnDMAITHandler(); }
extern "C" void DMA2_Stream1_IRQHandler() { uart6.OnDMARxITHandler(); }
extern "C" void DMA2_Stream2_IRQHandler() { uart1.OnDMARxITHandler(); }
extern "C" void DMA2_Stream6_IRQHandler() { uart6.OnDMAITHandler(); }
extern "C" void DMA2_Stream7_IRQHandler() { uart1.OnDMAITHandler(); }

void UART::DMATransmit(uint8_t* const data, const uint32_t size)
{
    if (!data || !size || size > UART_MAX_LEN || !huart.hdmatx || !tx_mutex) return;
    const bool scheduled = xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
    if (scheduled && xSemaphoreTake(tx_mutex, pdMS_TO_TICKS(10)) != pdTRUE) return;
    if (tx_busy) { if (scheduled) xSemaphoreGive(tx_mutex); ++tx_errors; return; }
    __HAL_DMA_DISABLE(huart.hdmatx);
    while (huart.hdmatx->Instance->CR & DMA_SxCR_EN) {}
    memcpy(tx_buffer, data, size);
    huart.hdmatx->Instance->NDTR = size;
    huart.hdmatx->Instance->M0AR = reinterpret_cast<uint32_t>(tx_buffer);
    DMAClearAllFlags(huart.hdmatx);
    tx_busy = true;
    __DMB();
    __HAL_DMA_ENABLE(huart.hdmatx);
    if (scheduled) xSemaphoreGive(tx_mutex);
}
void UART::UARTTransmit(uint8_t* data, uint32_t size)
{
    if (!data || !size || size > 65535U || !huart.Instance || !tx_mutex) return;
    const bool scheduled = xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
    if (scheduled && xSemaphoreTake(tx_mutex, pdMS_TO_TICKS(10)) != pdTRUE) return;
    // Reject overlapping polling/DMA use instead of corrupting the UART stream.
    if (tx_busy) ++tx_errors;
    else if (HAL_UART_Transmit(&huart, data, size, 100) != HAL_OK) ++tx_errors;
    if (scheduled) xSemaphoreGive(tx_mutex);
}
