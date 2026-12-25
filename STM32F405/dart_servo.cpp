#include "dart_servo.h"
#include "tim.h"

namespace {
    TIM servo_timer;
    bool initialized = false;
    const uint32_t channels[4] = {
        TIM_CHANNEL_1, TIM_CHANNEL_2, TIM_CHANNEL_3, TIM_CHANNEL_4
    };
    const gpio pins[4] = {
        {GPIOA, GPIO_PIN_0}, {GPIOA, GPIO_PIN_1},
        {GPIOA, GPIO_PIN_2}, {GPIOA, GPIO_PIN_3}
    };
	bool ValidPulse(uint16_t us) { return us >= 500 && us <= 2500; }//检查脉宽是否在有效范围内，需要根据实际测试将范围缩小
}

bool DartServoIsReady() { return initialized; }

bool DartServoInit(const uint16_t initial_us[4])
{
    if (initialized || !initial_us) return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!ValidPulse(initial_us[i])) return false;

    servo_timer.Init(PWM, TIM2, 50);
    // 当前 84 MHz TIM2 时钟；以后改时钟时重新核对。
    if (servo_timer.htim.Init.Prescaler != 83 ||
        servo_timer.htim.Init.Period != 19999) return false;

    TIM_OC_InitTypeDef oc{};
    oc.OCMode = TIM_OCMODE_PWM1;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;
    for (unsigned i = 0; i < 4; ++i) {
        oc.Pulse = initial_us[i];
        if (HAL_TIM_PWM_ConfigChannel(&servo_timer.htim, &oc, channels[i])
            != HAL_OK) return false;
        servo_timer.MspPostInit(pins[i]);
    }
    for (unsigned i = 0; i < 4; ++i) {
        if (HAL_TIM_PWM_Start(&servo_timer.htim, channels[i]) != HAL_OK) {
            for (unsigned j = 0; j < i; ++j)
                (void)HAL_TIM_PWM_Stop(&servo_timer.htim, channels[j]);
            return false;
        }
    }
    initialized = true;
    return true;
}

bool DartServoWriteUs(unsigned id, uint16_t pulse_us)
{
    if (!initialized || id >= 4 || !ValidPulse(pulse_us)) return false;
    __HAL_TIM_SET_COMPARE(&servo_timer.htim, channels[id], pulse_us);
    return true;
}