#pragma once
#include "stm32f4xx_hal.h"
#include "gpio.h"

namespace StepperConfig
{
	constexpr uint32_t pulse_per_rev = 3200; // 驱动器细分数（DM430S: 3200 = 16细分）
	constexpr float    lead_mm = 4.0f;       // 滚珠丝杠导程(mm/圈)，按实际丝杠修改
	constexpr uint32_t min_freq_hz = 100;    // 最低脉冲频率
	constexpr uint32_t max_freq_hz = 8000;   // 最高脉冲频率（防高速丢步）
}

class Stepper
{
public:
	// 构造函数：只存软件参数，不碰硬件
	Stepper(uint32_t channel, gpio pul_pin, gpio dir_pin);

	// 硬件初始化：PC6=TIM8_CH1(PWM脉冲)，PC7=普通GPIO(高低电平方向)
	void Init();

	void SetSpeed(int32_t freq_hz);                    // 连续调速（>0正转，<0反转，=0停转锁轴）
	void MoveAngle(float angle_deg, uint32_t freq_hz); // 定角度转动，转完自动停
	void MoveMm(float mm, uint32_t freq_hz);           // 定毫米移动，走完自动停
	void Stop();                                       // 急停锁轴
	void OnPulseIRQ();                                 // 供 TIM8 更新中断调用

	bool IsBusy() const { return m_pos_mode && (m_remain_pulses > 0); }
	int32_t GetSteps() const { return m_cur_steps; }

	TIM_HandleTypeDef m_htim{};

private:
	void ApplyFreq(uint32_t freq_hz);

	uint32_t m_channel = TIM_CHANNEL_1;
	gpio     m_pul_pin{};
	gpio     m_dir_pin{};
	int8_t   m_dir = 1;
	volatile bool     m_pos_mode = false;
	volatile uint32_t m_remain_pulses = 0;
	volatile int32_t  m_cur_steps = 0;
};

extern Stepper yaw_stepper;
