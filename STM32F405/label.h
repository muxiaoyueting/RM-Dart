#pragma once
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

/*
ͷ�ļ��в�Ҫ����ȫ�ֱ������壬�ɽ��к궨��
ȫ�ֱ�����extern����������ͷ�ļ��������multiple defined
*/

#define CAN1_MOTOR_NUM 3
#define CAN2_MOTOR_NUM 3

#define CHASSIS_MOTOR_NUM 4
#define PANTILE_MOTOR_NUM 2
#define SHOOTER_MOTOR_NUM 3
#define SUPPLY_MOTOR_NUM 1


#define RcQueueHandle Uart2QueueHandler
#define ImuQueueHandle Uart5QueueHandler
#define JudgementQueueHandle Uart3QueueHandler

#define degreeToMechanical(a) ((a)*8192.f/360.f)
#define mechanicalToDegree(a) ((a)*360.f/8192.f)

#ifndef PI
#define PI 3.1415926
#endif // !PI


class PARAMETER
{
public:

	float pitch_max{}, imu_pitch_max{}, pitch_min{}, imu_pitch_min{}, orgin_pitch{}, initial_pitch{}, initial_yaw{};
	int32_t ace_speed{}, max_speed{}, rota_speed{};
	int32_t pitch_speed{}, yaw_speed{};

	int32_t dart_pull_counts = 0;
	int32_t dart_step_counts = 0;
	int32_t dart_tolerance_counts = 0;
	int dart_left_sign = 1, dart_right_sign = 1, dart_screw_sign = 1;
	float dart_sync_kp = 0;
	uint16_t servo_initial_us[4]{};
	uint16_t trigger_release_us = 0;
	uint32_t trigger_release_ms = 0, trigger_ready_ms = 0;
	uint32_t dart_home_stable_ms = 0;

	void Init();


};


//�������ȼ�
#define START_TASK_PRIO		1
//�����ջ��С	
#define START_STK_SIZE 		128  
//������
extern TaskHandle_t StartTask_Handler;
//������

#define LED_TASK_PRIO		1
#define LED_STK_SIZE 		128  
extern TaskHandle_t LedTask_Handler;

#define DECODE_TASK_PRIO		3
#define DECODE_STK_SIZE 		128  
extern TaskHandle_t DecodeTask_Handler;

#define RC_TASK_PRIO		3	
#define RC_STK_SIZE 		256  
extern TaskHandle_t RcTask_Handler;

#define CONTROL_TASK_PRIO		2
#define CONTROL_STK_SIZE 		128  
extern TaskHandle_t ControlTask_Handler;

#define MOTOR_TASK_PRIO		2
#define MOTOR_STK_SIZE 		256  
extern TaskHandle_t MotorTask_Handler;

#define CANTX_TASK_PRIO		2
#define CANTX_STK_SIZE 		256 
extern TaskHandle_t CanTxTask_Handler;

extern PARAMETER para;
