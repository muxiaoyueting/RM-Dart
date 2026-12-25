#include "control.h"
#include "tim.h"
#include "judgement.h"
#include "HTmotor.h"
#include "dart_servo.h"
#include <algorithm>

void CONTROL::Init(std::vector<Motor*> motor)
{
    unsigned num1 = 0, num2 = 0, num3 = 0, num4 = 0;
    for (auto* instance : motor)
    {
        if (!instance) continue;
        switch (instance->function)
        {
        case function_type::chassis:
            if (num1 < CHASSIS_MOTOR_NUM) chassis_motor[num1++] = instance;
            break;
        case function_type::pantile:
            if (num2 < PANTILE_MOTOR_NUM) pantile_motor[num2++] = instance;
            break;
        case function_type::shooter:
            if (num3 < SHOOTER_MOTOR_NUM) shooter_motor[num3++] = instance;
            break;
        case function_type::supply:
            if (num4 < SUPPLY_MOTOR_NUM) {
                supply_motor[num4] = instance;
                instance->spinning = false;
                instance->need_curcircle = false;
                ++num4;
            }
            break;
        default:
            break;
        }
    }
    if (pantile_motor[PANTILE::PITCH])
        pantile_motor[PANTILE::PITCH]->setangle = para.initial_pitch;
    if (pantile_motor[PANTILE::YAW])
        pantile_motor[PANTILE::YAW]->setangle = para.initial_yaw;
}


void CONTROL::Control_Pantile(int32_t ch_yaw, int32_t ch_pitch)
{
	
}

void CONTROL::PANTILE::Keep_Pantile(float angleKeep, PANTILE::TYPE type,IMU frameOfReference)
{
	
}

void CONTROL::CHASSIS::Keep_Direction()
{


}

void CONTROL::CHASSIS::Update()
{

}

void CONTROL::PANTILE::Update()
{
	
}

void CONTROL::SHOOTER::Update()
{
    Motor* l = ctrl.shooter_motor[0];
    Motor* r = ctrl.shooter_motor[1];
    Motor* s = ctrl.shooter_motor[2];

    if (!l || !r || !s)
    {
        if (l) l->output_enabled = false;
        if (r) r->output_enabled = false;
        if (s) s->output_enabled = false;
        manual_active = false;
        return;
    }

    const uint32_t now_ms = HAL_GetTick();

    // 每台电机独立记录是否已进入手控
    static bool motor_manual_active[3] = { false, false, false };

    // 同时检查模式，避免原 RC_Control 切到 FIRE 后遗留 DJI_ctrl=true
    if (DJI_ctrl && ctrl.mode == CONTROL::FIRE_CONTROL)
    {
        if (!manual_active)
        {
            manual_last_ms = now_ms;
            manual_active = true;

            motor_manual_active[0] = false;
            motor_manual_active[1] = false;
            motor_manual_active[2] = false;
        }

        uint32_t elapsed_ms = now_ms - manual_last_ms;
        manual_last_ms = now_ms;

        elapsed_ms = std::min(elapsed_ms, uint32_t(20));

        const float dt = elapsed_ms * 0.001f;

        const float delta_counts = float(target_speed) * 8192.f / 60.f * dt;
        const float screw_delta_counts = float(target_screw_speed) * 8192.f / 60.f * dt;

        // 左侧电机：未收到位置反馈时，仅关闭本电机
        if (l->HasPositionFeedback())
        {
            if (!motor_manual_active[0])
            {
                l->setangle = float(l->sum_angle);
                motor_manual_active[0] = true;
            }
            else
            {
                l->setangle += delta_counts * para.dart_left_sign;
            }

            l->output_enabled = true;
        }
        else
        {
            l->output_enabled = false;
            motor_manual_active[0] = false;
        }

        // 右侧电机 ID2：不再依赖左侧电机是否已连接
        if (r->HasPositionFeedback())
        {
            if (!motor_manual_active[1])
            {
                r->setangle = float(r->sum_angle);
                motor_manual_active[1] = true;
            }
            else
            {
                r->setangle -= delta_counts * para.dart_right_sign;
            }

            r->output_enabled = true;
        }
        else
        {
            r->output_enabled = false;
            motor_manual_active[1] = false;
        }

        //丝杆处电机
        if (s->HasPositionFeedback())
        {
            if (!motor_manual_active[2])
            {
                s->setangle = float(s->sum_angle);
                motor_manual_active[2] = true;
            }
            else
            {
                s->setangle -= screw_delta_counts * para.dart_screw_sign;
            }

            s->output_enabled = true;
        }
        else
        {
            s->output_enabled = false;
            motor_manual_active[2] = false;
        }

        fire_request = false;
        return;
    }
    else
    {
        const bool fire = fire_request;
        fire_request = false;

        l->output_enabled = r->output_enabled = s->output_enabled = false;
        manual_active = false;
        motor_manual_active[0] = false;
        motor_manual_active[1] = false;
        motor_manual_active[2] = false;

        auto enter = [&](STATE next)
        {
            state = next;
            state_ms = now_ms;
        };

        const float xl =
            float(int64_t(l->sum_angle) - home_left) *
            para.dart_left_sign;

        const float xr =
            float(int64_t(r->sum_angle) - home_right) *
            para.dart_right_sign;

        switch (state)
        {
        case WAIT:
            if (fire && home)
            {
                home_left = l->sum_angle;
                home_right = r->sum_angle;
                reference_counts = 0;
                left_home = false;

                l->setangle = float(home_left);
                r->setangle = float(home_right);

                enter(PULL);
            }
            break;

        case PULL:
        {
            if (!home)
                left_home = true;

            reference_counts = std::min(
                float(para.dart_pull_counts),
                reference_counts + float(para.dart_step_counts));

            const float correction =
                para.dart_sync_kp * (xl - xr);

            const float tl = std::max(
                0.f,
                std::min(
                    reference_counts - correction,
                    float(para.dart_pull_counts)));

            const float tr = std::max(
                0.f,
                std::min(
                    reference_counts + correction,
                    float(para.dart_pull_counts)));

            l->setangle =
                float(home_left) + tl * para.dart_left_sign;

            r->setangle =
                float(home_right) + tr * para.dart_right_sign;

            l->output_enabled = r->output_enabled = true;

            if (left_home &&
                std::fabs(xl - para.dart_pull_counts) <=
                    para.dart_tolerance_counts &&
                std::fabs(xr - para.dart_pull_counts) <=
                    para.dart_tolerance_counts)
            {
                l->output_enabled = r->output_enabled = false;

                DartServoWriteUs(3, para.trigger_release_us);
                enter(TRIGGER_RELEASE);
            }
            break;
        }

        case TRIGGER_RELEASE:
            if (uint32_t(now_ms - state_ms) >=
                para.trigger_release_ms)
            {
                home_timing = false;
                enter(WAIT_RETURN);
            }
            break;

        case WAIT_RETURN:
            if (!home)
            {
                home_timing = false;
            }
            else if (left_home)
            {
                if (!home_timing)
                {
                    home_timing = true;
                    home_ms = now_ms;
                }

                if (uint32_t(now_ms - home_ms) >=
                    para.dart_home_stable_ms)
                {
                    DartServoWriteUs(3, para.servo_initial_us[3]);
                    enter(REARM);
                }
            }
            break;

        case REARM:
            if (home &&
                uint32_t(now_ms - state_ms) >=
                    para.trigger_ready_ms)
            {
                enter(WAIT);
            }
            break;
        }
    }
}

float CONTROL::CHASSIS::Ramp(float setval, float curval, uint32_t RampSlope)
{

	if ((setval - curval) >= 0)
	{
		curval += RampSlope;
		curval = std::min(curval, setval);
	}
	else
	{
		curval -= RampSlope;
		curval = std::max(curval, setval);
	}

	return curval;
}

float CONTROL::GetDelta(float delta)
{
	if (delta <= -180.f)
	{
		delta += 360.f;
	}

	if (delta > 180.f)
	{
		delta -= 360.f;
	}
	return delta;
}

int16_t CONTROL::Setrange(const int16_t original, const int16_t range)
{
	return fmaxf(fminf(range, original), -range);
}
