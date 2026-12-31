#include "stepper.h"
#include <cmath>

Stepper::Stepper(uint32_t channel, gpio pul_pin, gpio dir_pin)
	: m_channel(channel)
	, m_pul_pin(pul_pin)
	, m_dir_pin(dir_pin)
{
}

void Stepper::Init()
{
	// 1. 开启 TIM8(APB2 168MHz) 和 GPIOC 时钟
	__HAL_RCC_TIM8_CLK_ENABLE();
	__HAL_RCC_GPIOC_CLK_ENABLE();

	// 2. 配置 PC7 为普通推挽输出（DIR+ 高低电平控正反转）
	GPIO_Init(m_dir_pin.GPIOx, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, m_dir_pin.Pin);
	HAL_GPIO_WritePin(m_dir_pin.GPIOx, m_dir_pin.Pin, GPIO_PIN_RESET);

	// 3. 配置 PC6 为 TIM8_CH1 复用推挽输出（PUL+ PWM 发脉冲）
	GPIO_InitTypeDef gpio_cfg{};
	gpio_cfg.Pin = m_pul_pin.Pin;
	gpio_cfg.Mode = GPIO_MODE_AF_PP;
	gpio_cfg.Pull = GPIO_NOPULL;
	gpio_cfg.Speed = GPIO_SPEED_FREQ_HIGH;
	gpio_cfg.Alternate = GPIO_AF3_TIM8;
	HAL_GPIO_Init(m_pul_pin.GPIOx, &gpio_cfg);

	// 4. 配置 TIM8 基础参数（168MHz / 168 = 1MHz，1格 = 1us）
	// 注意：不调用 HAL_TIM_PWM_Init，避免 tim.cpp 中硬编码 APB1ENR 的 MspInit 干扰 TIM8
	m_htim.Instance = TIM8;
	m_htim.Init.Prescaler = 168u - 1u;
	m_htim.Init.CounterMode = TIM_COUNTERMODE_UP;
	m_htim.Init.Period = 1000u - 1u;
	m_htim.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
	m_htim.Init.RepetitionCounter = 0;
	m_htim.State = HAL_TIM_STATE_READY;
	TIM_Base_SetConfig(m_htim.Instance, &m_htim.Init);
	m_htim.Instance->CR1 |= TIM_CR1_ARPE; // 开启预装载，动态变速防卡死

	// 5. 配置 TIM8_CH1 为 PWM1 模式（初始占空比 0，停转）
	TIM_OC_InitTypeDef oc_cfg{};
	oc_cfg.OCMode = TIM_OCMODE_PWM1;
	oc_cfg.Pulse = 0;
	oc_cfg.OCPolarity = TIM_OCPOLARITY_HIGH;
	oc_cfg.OCNPolarity = TIM_OCNPOLARITY_HIGH;
	oc_cfg.OCFastMode = TIM_OCFAST_DISABLE;
	oc_cfg.OCIdleState = TIM_OCIDLESTATE_RESET;
	oc_cfg.OCNIdleState = TIM_OCNIDLESTATE_RESET;
	HAL_TIM_PWM_ConfigChannel(&m_htim, &oc_cfg, m_channel);

	// 6. 配置 TIM8 更新中断（FreeRTOS 下优先级 >= 5，仅定步模式开启）
	HAL_NVIC_SetPriority(TIM8_UP_TIM13_IRQn, 6, 0);
	HAL_NVIC_EnableIRQ(TIM8_UP_TIM13_IRQn);

	Stop();
}

void Stepper::ApplyFreq(uint32_t freq_hz)
{
	if (freq_hz < StepperConfig::min_freq_hz) freq_hz = StepperConfig::min_freq_hz;
	if (freq_hz > StepperConfig::max_freq_hz) freq_hz = StepperConfig::max_freq_hz;

	uint32_t arr = (1000000u / freq_hz) - 1u;
	__HAL_TIM_SET_AUTORELOAD(&m_htim, arr);
	__HAL_TIM_SET_COMPARE(&m_htim, m_channel, (arr + 1u) / 2u); // 50% 占空比方波
}

void Stepper::SetSpeed(int32_t freq_hz)
{
	if (freq_hz == 0)
	{
		Stop();
		return;
	}

	m_pos_mode = false;
	m_remain_pulses = 0;

	if (freq_hz > 0)
	{
		m_dir = 1;
		HAL_GPIO_WritePin(m_dir_pin.GPIOx, m_dir_pin.Pin, GPIO_PIN_SET);
	}
	else
	{
		m_dir = -1;
		HAL_GPIO_WritePin(m_dir_pin.GPIOx, m_dir_pin.Pin, GPIO_PIN_RESET);
		freq_hz = -freq_hz;
	}

	__HAL_TIM_DISABLE_IT(&m_htim, TIM_IT_UPDATE); // 连续调速纯硬件 PWM，不开更新中断
	ApplyFreq(static_cast<uint32_t>(freq_hz));
	m_htim.Instance->CCER |= TIM_CCER_CC1E; // 使能 CH1 输出
	m_htim.Instance->BDTR |= TIM_BDTR_MOE;  // 使能高级定时器 TIM8 主输出总闸
	m_htim.Instance->CR1  |= TIM_CR1_CEN;   // 启动计数
}

void Stepper::MoveAngle(float angle_deg, uint32_t freq_hz)
{
	if (fabsf(angle_deg) < 0.01f || freq_hz == 0) return;

	if (angle_deg > 0.0f)
	{
		m_dir = 1;
		HAL_GPIO_WritePin(m_dir_pin.GPIOx, m_dir_pin.Pin, GPIO_PIN_SET);
	}
	else
	{
		m_dir = -1;
		HAL_GPIO_WritePin(m_dir_pin.GPIOx, m_dir_pin.Pin, GPIO_PIN_RESET);
		angle_deg = -angle_deg;
	}

	uint32_t pulses = static_cast<uint32_t>(angle_deg / 360.0f * StepperConfig::pulse_per_rev + 0.5f);
	if (pulses == 0) return;

	m_pos_mode = true;
	m_remain_pulses = pulses;

	ApplyFreq(freq_hz);
	__HAL_TIM_SET_COUNTER(&m_htim, 0);
	__HAL_TIM_CLEAR_FLAG(&m_htim, TIM_FLAG_UPDATE);
	__HAL_TIM_ENABLE_IT(&m_htim, TIM_IT_UPDATE);
	m_htim.Instance->CCER |= TIM_CCER_CC1E;
	m_htim.Instance->BDTR |= TIM_BDTR_MOE;
	m_htim.Instance->CR1  |= TIM_CR1_CEN;
}

void Stepper::MoveMm(float mm, uint32_t freq_hz)
{
	MoveAngle((mm / StepperConfig::lead_mm) * 360.0f, freq_hz);
}

void Stepper::Stop()
{
	m_pos_mode = false;
	m_remain_pulses = 0;
	__HAL_TIM_DISABLE_IT(&m_htim, TIM_IT_UPDATE);
	__HAL_TIM_SET_COMPARE(&m_htim, m_channel, 0);
	m_htim.Instance->CCER &= ~TIM_CCER_CC1E;
	m_htim.Instance->CR1  &= ~TIM_CR1_CEN;
}

void Stepper::OnPulseIRQ()
{
	m_cur_steps += m_dir;
	if (m_pos_mode && m_remain_pulses > 0)
	{
		m_remain_pulses--;
		if (m_remain_pulses == 0)
		{
			Stop();
		}
	}
}

// TIM8 更新中断服务函数（无需改动 tim.cpp）
extern "C" void TIM8_UP_TIM13_IRQHandler(void)
{
	if (__HAL_TIM_GET_FLAG(&yaw_stepper.m_htim, TIM_FLAG_UPDATE) != RESET &&
		__HAL_TIM_GET_IT_SOURCE(&yaw_stepper.m_htim, TIM_IT_UPDATE) != RESET)
	{
		__HAL_TIM_CLEAR_IT(&yaw_stepper.m_htim, TIM_IT_UPDATE);
		yaw_stepper.OnPulseIRQ();
	}
}
