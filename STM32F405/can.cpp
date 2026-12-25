#include "can.h"
#include "label.h"
#include "string.h"
#include "semphr.h"
#include "framework_diag.h"

/*
* @brief		CANͨ�ų�ʼ������
* @param		CANͨ������ַ
*/
void CAN::Init(CAN_TypeDef* instance)
{
    const uint32_t saved_basepri = __get_BASEPRI();
    tx_mutex = xSemaphoreCreateMutex();
    // The legacy FreeRTOS port leaves BASEPRI raised before the scheduler starts.
    if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED)
        __set_BASEPRI(saved_basepri);
    if (!tx_mutex) FrameworkFail(3, __FILE__, __LINE__);
    hcan.pTxMsg = &TxMessage;
    hcan.pRxMsg = &RxMessage;
	hcan.Instance = instance;				//can����ַ��ֵ
	hcan.Init.Prescaler = 6;				//��Ƶϵ��������һ��
	hcan.Init.Mode = CAN_MODE_NORMAL;		//��ͨģʽ
	hcan.Init.SJW = CAN_SJW_1TQ;			//ͬ����Ϊ1���ֽ�
	hcan.Init.BS1 = CAN_BS1_2TQ;			//��λ�����1Ϊ2���ֽ�
	hcan.Init.BS2 = CAN_BS2_4TQ;			//��λ�����2Ϊ4���ֽ�
	hcan.Init.TTCM = DISABLE;				//��ʱ�䴥��ͨ��ģʽ
	hcan.Init.ABOM = ENABLE;				//�����Զ����߹���
	hcan.Init.AWUM = ENABLE;				//�����Զ�����
	hcan.Init.NART = DISABLE;				//��ֹ�����Զ��ش���������ֻ��һ��
	hcan.Init.RFLM = DISABLE;				//��ֹ�����������
	hcan.Init.TXFP = DISABLE;				//�������ȼ���EANBLE:ID���� DISABLE:��������
    if (HAL_CAN_Init(&hcan) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);
    InitFilter();
    if (HAL_CAN_Receive_IT(&hcan, CAN_FIFO0) != HAL_OK)
        FrameworkFail(6, __FILE__, __LINE__);
}

/*
 * @brief      CAN��������ʼ��
*/
void CAN::InitFilter()
{
	//can1 &can2 use same filter config
	CAN_FilterConfTypeDef CAN_FilterConfigStructure{};

	//can1(0-13)��can2(14-27)�ֱ�õ�һ���filter
	if (hcan.Instance == CAN1)
	{
		CAN_FilterConfigStructure.FilterNumber = 0;								//ѡ�������0
	}
	else if (hcan.Instance == CAN2)
	{
		CAN_FilterConfigStructure.FilterNumber = 14;							//ѡ�������0
	}
	CAN_FilterConfigStructure.FilterMode = CAN_FILTERMODE_IDMASK;				//����ģʽ
	CAN_FilterConfigStructure.FilterScale = CAN_FILTERSCALE_32BIT;				//32λ��
	CAN_FilterConfigStructure.FilterIdHigh = 0x0000;
	CAN_FilterConfigStructure.FilterIdLow = 0x0000;
	CAN_FilterConfigStructure.FilterMaskIdHigh = 0x0000;
	CAN_FilterConfigStructure.FilterMaskIdLow = 0x0000;							//������������
	CAN_FilterConfigStructure.FilterFIFOAssignment = CAN_FilterFIFO0;			//������������FIFO0
	CAN_FilterConfigStructure.FilterActivation = ENABLE;						//���������
	CAN_FilterConfigStructure.BankNumber = 14;

	if (HAL_CAN_ConfigFilter(&hcan, &CAN_FilterConfigStructure) != HAL_OK)
        FrameworkFail(6, __FILE__, __LINE__);

	hcan.pTxMsg = &TxMessage;
	hcan.pRxMsg = &RxMessage;
}

/*
 * @brief       CAN��������
 * @param       *hcan    : CAN���ָ��
*/
void HAL_CAN_MspInit(CAN_HandleTypeDef* hcan)
{
	GPIO_InitTypeDef GPIO_InitStruct{};
	if (hcan->Instance == CAN1)
	{
		/* Peripheral clock enable */
		__HAL_RCC_CAN1_CLK_ENABLE();
		__HAL_RCC_GPIOA_CLK_ENABLE();
		/**CAN1 GPIO Configuration
		PD0     ------> CAN1_RX
		PD1     ------> CAN1_TX*/
		GPIO_InitStruct.Pin = GPIO_PIN_11 | GPIO_PIN_12;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_NOPULL;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF9_CAN1;
		HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
		/* Peripheral interrupt init */
		HAL_NVIC_SetPriority(CAN1_TX_IRQn, 7, 0);
		HAL_NVIC_EnableIRQ(CAN1_TX_IRQn);
		HAL_NVIC_SetPriority(CAN1_RX0_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(CAN1_RX0_IRQn);
	}
	else if (hcan->Instance == CAN2)
	{
		/* Peripheral clock enable */
		__HAL_RCC_CAN1_CLK_ENABLE();
        __HAL_RCC_CAN2_CLK_ENABLE();
		__HAL_RCC_GPIOB_CLK_ENABLE();
		/**CAN1 GPIO Configuration
		PB12     ------> CAN2_RX
		PB13     ------> CAN2_TX*/
		GPIO_InitStruct.Pin = GPIO_PIN_12 | GPIO_PIN_13;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_NOPULL;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF9_CAN2;
		HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
		/* Peripheral interrupt init */
		HAL_NVIC_SetPriority(CAN2_TX_IRQn, 7, 0);
		HAL_NVIC_EnableIRQ(CAN2_TX_IRQn);
		HAL_NVIC_SetPriority(CAN2_RX0_IRQn, 6, 0);
		HAL_NVIC_EnableIRQ(CAN2_RX0_IRQn);
	}
}


/*
 * @brief       CANͨ�Ŵ��亯��
 * @param       ID		:	CAN����ID
 * @param		*pData	: 	������������
 * @param		len		:	�������ݳ���
*/
HAL_StatusTypeDef CAN::Transmit(const uint32_t ID, const uint8_t* const pData, const uint8_t len)
{
    if (!pData || len > 8 || ID > 0x7FF || !hcan.Instance || !tx_mutex)
        return HAL_ERROR;
    const bool scheduled = xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
    if (scheduled && xSemaphoreTake(tx_mutex, pdMS_TO_TICKS(10)) != pdTRUE)
        return HAL_BUSY;
    hcan.pTxMsg->StdId = ID;
    hcan.pTxMsg->IDE = CAN_ID_STD;
    hcan.pTxMsg->RTR = CAN_RTR_DATA;
    hcan.pTxMsg->DLC = len;
    memcpy(hcan.pTxMsg->Data, pData, len);
    const HAL_StatusTypeDef result = HAL_CAN_Transmit(&hcan, 10);
    if (result != HAL_OK)
    {
        ++tx_errors;
        SET_BIT(hcan.Instance->TSR, CAN_TSR_ABRQ0 | CAN_TSR_ABRQ1 | CAN_TSR_ABRQ2);
        hcan.State = HAL_CAN_STATE_READY;
        (void)HAL_CAN_Receive_IT(&hcan, CAN_FIFO0);
    }
    if (scheduled) xSemaphoreGive(tx_mutex);
    return result;
}

/*
 * @brief       CANͨ�Ž��ջص�����
 * @param       *hcan		:	CAN���ָ��
*/
void HAL_CAN_RxCpltCallback(CAN_HandleTypeDef* hcan)
{
	CAN* bus = hcan == &can1.hcan ? &can1 :
		hcan == &can2.hcan ? &can2 : nullptr;

	if (!bus || !hcan->pRxMsg) return;

	const auto& message = *hcan->pRxMsg;

	if (message.IDE == CAN_ID_STD && message.RTR == CAN_RTR_DATA && message.DLC == 8)
	{
		// ��һ���滻ԭ����ͨ����Ľ��շ�֧
		if (message.StdId >= 0x201 &&
			message.StdId < 0x201 + 12)
		{
			const unsigned i = message.StdId - 0x201;
			memcpy(bus->data[i], message.Data, 8);
			bus->rx_seen[i] = true;
		}
		else if (bus == &can2 && message.StdId == 1)
		{
			memcpy(bus->jointidata[0], message.Data, 8);
		}
	}

	// Match the working reference: re-enable RX without taking the TX-held HAL lock.
	__HAL_CAN_ENABLE_IT(hcan, CAN_IT_FMP0);
}

extern "C" void CAN1_TX_IRQHandler()
{
	HAL_CAN_IRQHandler(&can1.hcan);
}
extern "C" void CAN1_RX0_IRQHandler()
{
	HAL_CAN_IRQHandler(&can1.hcan);
}
extern "C" void CAN2_TX_IRQHandler()
{
	HAL_CAN_IRQHandler(&can2.hcan);
}
extern "C" void CAN2_RX0_IRQHandler()
{
	HAL_CAN_IRQHandler(&can2.hcan);
}
