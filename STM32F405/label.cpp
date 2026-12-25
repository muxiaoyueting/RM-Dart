#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "label.h"

void PARAMETER::Init()
{
	pitch_min = 0, pitch_max = 8192, initial_pitch = 4096, initial_yaw = 4900;
	imu_pitch_max = 18, imu_pitch_min = 16;
	ace_speed = 1000, max_speed = 3000, rota_speed = 3000;
	pitch_speed = 2, yaw_speed = 2;

	servo_initial_us[0] = 750;  // PA0，TIM2_CH1，剪叉机构右侧舵机，uart4_tx
    servo_initial_us[1] = 1950;  // PA1，TIM2_CH2，剪叉机构左侧舵机，uart4_rx
    servo_initial_us[2] = 1500;  // PA2，TIM2_CH3，usart2_tx
    servo_initial_us[3] = 1800;  // PA3，TIM2_CH4，卡住飞镖，usart2_rx
}




/*
����������
*/
TaskHandle_t StartTask_Handler;
TaskHandle_t LedTask_Handler;
TaskHandle_t DecodeTask_Handler;
TaskHandle_t ControlTask_Handler;
TaskHandle_t MotorTask_Handler;
TaskHandle_t CanTxTask_Handler;

