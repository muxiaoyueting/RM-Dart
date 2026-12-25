#include "tim.h"
#include "framework_diag.h"
#include <cmath>

TIM_HandleTypeDef* phtim[4];

TIM& TIM::Init(const uint32_t Mode, TIM_TypeDef* TIM, const uint32_t frequency)
{
	if (!frequency || (TIM != TIM2 && TIM != TIM3 && TIM != TIM4))
        FrameworkFail(7, __FILE__, __LINE__);
    RCC_ClkInitTypeDef clocks{};
    uint32_t latency = 0;
    HAL_RCC_GetClockConfig(&clocks, &latency);
    uint32_t clock = HAL_RCC_GetPCLK1Freq();
    if (clocks.APB1CLKDivider != RCC_HCLK_DIV1) clock *= 2;
    if (frequency > clock) FrameworkFail(7, __FILE__, __LINE__);
    // Prefer a 1-us counter where the requested period is exactly representable.
    uint32_t divider, period;
    if (clock % 1000000U == 0 && frequency <= 1000000U &&
        1000000U % frequency == 0 && 1000000U / frequency <= 65536U)
    {
        divider = clock / 1000000U;
        period = 1000000U / frequency;
    }
    else
    {
        const uint64_t ticks = (uint64_t(clock) + frequency / 2) / frequency;
        divider = static_cast<uint32_t>((ticks + 65535U) / 65536U);
        const uint64_t denominator = uint64_t(frequency) * divider;
        period = static_cast<uint32_t>((clock + denominator / 2) / denominator);
    }
    if (!divider || divider > 65536U || !period || period > 65536U)
        FrameworkFail(7, __FILE__, __LINE__);
    htim.Init.Prescaler = divider - 1U;
    htim.Init.Period = period - 1U;
	htim.Instance = TIM;
	htim.Init.CounterMode = TIM_COUNTERMODE_UP;
	htim.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
	switch (Mode)
	{
	case BASE:if (HAL_TIM_Base_Init(&htim) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__); break;
	case PWM:if (HAL_TIM_PWM_Init(&htim) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__); break;
	case IC:if (HAL_TIM_IC_Init(&htim) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__); break;
	default:;
	}
	max_duty = htim.Init.Period;
	if (TIM == TIM2)phtim[1] = &htim;
	if (TIM == TIM3)phtim[2] = &htim;
	if (TIM == TIM4)phtim[3] = &htim;
	return *this;
}
void TIM::MspPostInit(const gpio r) const
{
	GPIO_InitTypeDef GPIO_InitStruct{};
	GPIO_CLK_ENABLE(r.GPIOx);

	GPIO_InitStruct.Pin = r.Pin;
	GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
	GPIO_InitStruct.Pull = GPIO_NOPULL;
	GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
	GPIO_InitStruct.Alternate = this->htim.Instance == TIM2 ? GPIO_AF1_TIM2 : GPIO_AF2_TIM3;//TIM\3\4¶¼ÊÇ0x02
	HAL_GPIO_Init(r.GPIOx, &GPIO_InitStruct);
}

extern "C" void TIM2_IRQHandler(void)
{
	if (phtim[1])HAL_TIM_IRQHandler(phtim[1]);
}
extern "C" void TIM3_IRQHandler(void)
{
	if (phtim[2])HAL_TIM_IRQHandler(phtim[2]);
}
extern "C" void TIM4_IRQHandler(void)
{
	if (phtim[3])HAL_TIM_IRQHandler(phtim[3]);
}

void TIM::BaseInit(void)
{
	TIM_ClockConfigTypeDef sClockSourceConfig{};
	TIM_MasterConfigTypeDef sMasterConfig{};

	sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
	HAL_TIM_ConfigClockSource(&htim, &sClockSourceConfig);

	sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
	sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
	HAL_TIMEx_MasterConfigSynchronization(&htim, &sMasterConfig);
	if (HAL_TIM_Base_Start_IT(&htim) != HAL_OK) FrameworkFail(6, __FILE__, __LINE__);
}
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef* tim_baseHandle)
{
	SET_BIT(RCC->APB1ENR, 0x1U << (((reinterpret_cast<unsigned>(tim_baseHandle->Instance) - APB1PERIPH_BASE)) / 0x400U));
	/* Delay after an RCC peripheral clock enabling */
	__IO uint32_t tmpreg = READ_BIT(RCC->APB1ENR, 0x1U << (((reinterpret_cast<unsigned>(tim_baseHandle->Instance) - APB1PERIPH_BASE)) / 0x400U));
	UNUSED(tmpreg);
	if (tim_baseHandle->Instance == TIM4)
	{
		HAL_NVIC_SetPriority(static_cast<IRQn_Type>((reinterpret_cast<unsigned>(tim_baseHandle->Instance) - APB1PERIPH_BASE) / 0x400U + 28), 0, 0);
	}
	else
	{
		HAL_NVIC_SetPriority(static_cast<IRQn_Type>((reinterpret_cast<unsigned>(tim_baseHandle->Instance) - APB1PERIPH_BASE) / 0x400U + 28), 0, 1);
	}
	HAL_NVIC_EnableIRQ(static_cast<IRQn_Type>((reinterpret_cast<unsigned>(tim_baseHandle->Instance) - APB1PERIPH_BASE) / 0x400U + 28));
}


extern "C" void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef * htim)
{
	
	if (timer == htim)
	{
        ++timer.counter;

		
	}
	

}

TIM& TIM::PWMInit(uint32_t channel, float duty, gpio r)
{
	TIM_MasterConfigTypeDef sMasterConfig{};
	TIM_OC_InitTypeDef sConfigOC{};

	sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
	sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
	HAL_TIMEx_MasterConfigSynchronization(&htim, &sMasterConfig);

	sConfigOC.OCMode = TIM_OCMODE_PWM1;
	sConfigOC.Pulse = static_cast<unsigned>(fmaxf(0.f, fminf(1.f, duty)) * (htim.Init.Period + 1));
	sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
	sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
	HAL_TIM_PWM_ConfigChannel(&htim, &sConfigOC, channel);

	this->MspPostInit(r);
	HAL_TIM_PWM_Start(&htim, channel);
	return *this;
}
void TIM::PWMDuty(const uint32_t channel, const float duty) const
{
	//*reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(htim.Instance->CCR1) + (channel - TIM_CHANNEL_1)) = (htim.Init.Period + 1) * duty - 1u;
	//__HAL_TIM_SET_COMPARE(&htim, channel, (htim.Init.Period + 1) * duty - 1u);
	__HAL_TIM_SET_COMPARE(&htim, channel,  duty );
}
void HAL_TIM_PWM_MspInit(TIM_HandleTypeDef* tim_pwmHandle)
{
	__IO uint32_t tmpreg = 0x00U;
	SET_BIT(RCC->APB1ENR, 0x1U << (((reinterpret_cast<unsigned>(tim_pwmHandle->Instance) - APB1PERIPH_BASE)) / 0x400U));
	/* Delay after an RCC perip heral clock enabling */
	tmpreg = READ_BIT(RCC->APB1ENR, 0x1U << (((reinterpret_cast<unsigned>(tim_pwmHandle->Instance) - APB1PERIPH_BASE)) / 0x400U));
	UNUSED(tmpreg);
}


void TIM::ICInit(int32_t channel, uint32_t ICPolarity, gpio r)
{
	TIM_MasterConfigTypeDef sMasterConfig{};
	TIM_IC_InitTypeDef sConfigIC{};
	this->MspPostInit(r);
	sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
	sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
	HAL_TIMEx_MasterConfigSynchronization(&htim, &sMasterConfig);

	sConfigIC.ICPolarity = ICPolarity;//TIM_INPUTCHANNELPOLARITY_RISING;
	sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
	sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
	sConfigIC.ICFilter = 0;
	HAL_TIM_IC_ConfigChannel(&htim, &sConfigIC, channel);
	HAL_TIM_IC_Start_IT(&htim, channel);
}
void HAL_TIM_IC_MspInit(TIM_HandleTypeDef* tim_icHandle)
{
	SET_BIT(RCC->APB1ENR, 0x1U << (((reinterpret_cast<unsigned>(tim_icHandle->Instance) - APB1PERIPH_BASE)) / 0x400U));
	/* Delay after an RCC peripheral clock enabling */
	__IO uint32_t tmpreg = READ_BIT(RCC->APB1ENR, 0x1U << (((reinterpret_cast<unsigned>(tim_icHandle->Instance) - APB1PERIPH_BASE)) / 0x400U));
	UNUSED(tmpreg);
	HAL_NVIC_SetPriority(static_cast<IRQn_Type>((reinterpret_cast<unsigned>(tim_icHandle->Instance) - APB1PERIPH_BASE) / 0x400U + 28), 0, 0);
	HAL_NVIC_EnableIRQ(static_cast<IRQn_Type>((reinterpret_cast<unsigned>(tim_icHandle->Instance) - APB1PERIPH_BASE) / 0x400U + 28));
}
extern "C" void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef * htim)
{
	if (htim->Instance == TIM4)
	{
		if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1)
		{
			//HAL_GPIO_TogglePin(GPIOG, GPIO_PIN_1);

			TIM_MasterConfigTypeDef sMasterConfig{};
			TIM_IC_InitTypeDef sConfigIC{};
			sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
			sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
			HAL_TIMEx_MasterConfigSynchronization(htim, &sMasterConfig);

			sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
			sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
			sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
			sConfigIC.ICFilter = 0;
			HAL_TIM_IC_ConfigChannel(htim, &sConfigIC, htim->Channel);
			HAL_TIM_IC_Start_IT(htim, htim->Channel);
		}
	}
}

