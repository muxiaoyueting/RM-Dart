#include "label.h"
#include "taskslist.h"
#include "can.h"
#include "motor.h"
#include "imu.h"
#include "RC.h"
#include "tim.h"
#include "control.h"
#include "led.h"
#include "delay.h"
#include "HTmotor.h"
#include "Power_read.h"
#include "framework_diag.h"
#include <cstring>
#include "dart_servo.h"
float Kp = 10;
float Kd = 0.6;
extern int start_flag;
volatile FrameworkDiagnostics framework_diag;

extern "C" void FrameworkFail(uint32_t code, const char* file, unsigned line)
{
    __disable_irq();
    framework_diag.fault_code = code;
    framework_diag.fault_file = file;
    framework_diag.fault_line = line;
    for (;;) {}
}
extern "C" void vApplicationStackOverflowHook(TaskHandle_t, char* name)
{
    for (unsigned i = 0; name && name[i] && i < 15; ++i)
        framework_diag.fault_task[i] = name[i];
    FrameworkFail(2, __FILE__, __LINE__);
}
extern "C" void vApplicationMallocFailedHook(void)
{
    FrameworkFail(3, __FILE__, __LINE__);
}
static void CreateTask(TaskFunction_t entry, const char* name, unsigned stack,
                       unsigned priority, TaskHandle_t* handle, unsigned bit)
{
    if (xTaskCreate(entry, name, stack, nullptr, priority, handle) != pdPASS)
        FrameworkFail(4, __FILE__, __LINE__);
    framework_diag.task_create_ok_mask |= (1U << bit);
}
static void TrackTask(unsigned index)
{
    ++framework_diag.task_cycles[index];
    framework_diag.stack_free_words[index] = uxTaskGetStackHighWaterMark(nullptr);
    framework_diag.heap_free_bytes = xPortGetFreeHeapSize();
}
void TASK::Init()
{
    CreateTask(start_task, "start_task", START_STK_SIZE,
               START_TASK_PRIO, &StartTask_Handler, 5);
    vTaskStartScheduler();
    FrameworkFail(5, __FILE__, __LINE__);
}
void start_task(void*)
{
    taskENTER_CRITICAL();
    // Stack sizes are words. Keep original task priorities and application calls.
    CreateTask(ArmTask, "ArmTask", 512, LED_TASK_PRIO, &LedTask_Handler, 0);
    CreateTask(DecodeTask, "DecodeTask", 512, DECODE_TASK_PRIO, &DecodeTask_Handler, 1);
    CreateTask(MotorUpdateTask, "MotorUpdateTask", 512, MOTOR_TASK_PRIO, &MotorTask_Handler, 2);
    CreateTask(CanTransimtTask, "CanTransimtTask", 512, CANTX_TASK_PRIO, &CanTxTask_Handler, 3);
    CreateTask(ControlTask, "ControlTask", 512, CONTROL_TASK_PRIO, &ControlTask_Handler, 4);
    taskEXIT_CRITICAL();
    vTaskDelete(nullptr);
}
int CNT = 0;
void MotorUpdateTask(void* pvParameters)
{
	
    TickType_t xlastWakeTime = xTaskGetTickCount();
	while (1)
	{
        TrackTask(2);
		taskENTER_CRITICAL();
		rc.Update();
		taskEXIT_CRITICAL();
        uint8_t input[12][8]{};
        bool seen[12]{};
        taskENTER_CRITICAL();
        memcpy(input, can1.data, sizeof(input));
        memcpy(seen, can1.rx_seen, sizeof(seen));
        taskEXIT_CRITICAL();

        // Manual POS control checks feedback separately for each bound motor.
        ctrl.shooter.Update();

        // Decode and control each motor exactly once, after its first feedback.
        for (auto& motor : can1_motor) {
            if (seen[motor.ID - ID1])
                motor.Ontimer(input, can1.temp_data);
        }

		for (auto& motor : can2_motor)motor.Ontimer(can2.data, can2.temp_data);

		DMmotor[0].State_Decode(can2, can2.jointidata)
			.DMmotor_Ontimer(can2, DMmotor[0].Kp, DMmotor[0].Kd, can2.jointpdata[0]);


	vTaskDelayUntil(&xlastWakeTime, pdMS_TO_TICKS(2));//��ʼִ�и�����֮��1ms��ִ�и�����
}
}

void CanTransimtTask(void* pvParameters)
{
    uint32_t tx_phase = 0;
    TickType_t xlastWakeTime = xTaskGetTickCount();
	while (true)
	{
        TrackTask(3);


		switch ((tx_phase++) % 3)
		{
		case 0:
				DMmotor[0].DMmotor_transmit(1);
			break;
		case 1:
			can1.Transmit(0x1ff, can1.temp_data + 8);
			can2.Transmit(0x1ff, can2.temp_data + 8);
			break;
		case 2:
			can1.Transmit(0x200, can1.temp_data);
			can2.Transmit(0x200, can2.temp_data);
		default:
			break;
		}
		
		vTaskDelayUntil(&xlastWakeTime, pdMS_TO_TICKS(1));//��ʼִ�и�����֮��1ms��ִ�и�����

	}
}

void ControlTask(void* pvParameters)
{
	while (true)
	{
        TrackTask(4);
		ctrl.chassis.Update();
		//ctrl.pantile.Update();
		//ctrl.shooter.Update();
		vTaskDelay(5);
	}
}


void DecodeTask(void* pvParameters)
{
	while (true)
	{
        TrackTask(1);
		rc.Decode();

		imu_pantile.Decode();
        power.Receive();
        power.Decode();
	
		vTaskDelay(5);
	}
}

void ArmTask(void* pvParameters)
{
	while (true)
	{
        TrackTask(0);
		//��ʼ��������
		DMmotor[0].DMmotorinit();
		power.Send();
		vTaskDelay(100);
	}
}





