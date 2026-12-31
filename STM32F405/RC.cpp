#include "label.h"
#include "RC.h"
#include "control.h"
#include "dart_servo.h"
#include "stepper.h"
#include <algorithm>

void RC::Init(UART* huart, USART_TypeDef* Instance,
    const uint32_t BaudRate)
{
    huart->Init(Instance, BaudRate).DMARxInit(nullptr);

    m_uart = huart;
    queueHandler = &huart->UartQueueHandler;
}

void RC::OnRC()
{
    RC_CheckState();
    RC_Control();
}

void RC::OnPC()
{
    
}

void RC::Update()
{
    OnRC();
    OnPC();
}

void RC::RC_CheckState()
{
    ctrl.mode = CONTROL::STOP;
    switch (RC_STATE(rc.s[0], rc.s[1]))
    {
        case RC_STATE(UP, UP):
        {
            ctrl.mode = CONTROL::FIRE;
            break;
        }

        case RC_STATE(UP, MID):
        {
            ctrl.mode = CONTROL::DART_CHANGE;
            break;
        }

        case RC_STATE(UP, DOWN):
        {
            ctrl.mode = CONTROL::AUTOAIM;
            break;
        }

        case RC_STATE(MID, UP):
        {
            ctrl.mode = CONTROL::FIRE_CONTROL;
            break;
        }

        case RC_STATE(MID, MID):
        {
            ctrl.mode = CONTROL::RESET;
            break;
        }

        case RC_STATE(MID, DOWN):
        {
            break;
        }
        
        case RC_STATE(DOWN, UP):
        {
            break;
        }

        case RC_STATE(DOWN, MID):
        {
            ctrl.mode = CONTROL::RESET;
            break;
        }

        case RC_STATE(DOWN, DOWN):
        {
            ctrl.mode = CONTROL::STOP;
            break;
        }

    default:
        break;
    }
}

void RC::RC_Control()
{
    static int last_mode = -1;

    const bool entering =
        last_mode >= 0 &&
        last_mode != static_cast<int>(ctrl.mode);

    if (ctrl.mode != CONTROL::FIRE_CONTROL &&
        ctrl.mode != CONTROL::FIRE)
    {
        ctrl.shooter.DJI_ctrl = false;
        ctrl.shooter.target_speed = 0;
        ctrl.shooter.fire_request = false;
    }

    if (ctrl.mode != CONTROL::DART_CHANGE)
    {
        yaw_stepper.Stop();
    }

    switch (ctrl.mode)
    {
    case CONTROL::FIRE:
    {
        if (entering &&
            ctrl.shooter.state == CONTROL::SHOOTER::WAIT)
        {
            ctrl.shooter.fire_request = true;
        }

        break;
    }

    case CONTROL::DART_CHANGE:
    {
        constexpr uint16_t up_us_A0   = 750;    //右侧舵机，越小向上转越多
        constexpr uint16_t down_us_A0 = 1750;   //右侧舵机，越大向下转越多
        constexpr uint16_t up_us_A1   = 1950;   //左侧舵机，越大向上转越多
        constexpr uint16_t down_us_A1 = 950;   //左侧舵机，越小向下转越多

        if (rc.ch[1] > 200)
        {
            DartServoWriteUs(0, up_us_A0);    // 摇杆向上：转到上位
            DartServoWriteUs(1, up_us_A1);
        }
         else if (rc.ch[1] < -200)
        {
            DartServoWriteUs(0, down_us_A0);  // 摇杆向下：转到下位
            DartServoWriteUs(1, down_us_A1);    
        }

        constexpr uint16_t up_us_A3   = 1800;    
        constexpr uint16_t down_us_A3 = 1500;   
        if (rc.ch[3] > 200)
        {
            DartServoWriteUs(3, up_us_A3);    // 摇杆向上：卡住飞镖
        }
        else if (rc.ch[3] < -200)
        {
            DartServoWriteUs(3, down_us_A3);  // 摇杆向下：释放飞镖
        }

        constexpr uint16_t up_us_A2   = 1800;    
        constexpr uint16_t down_us_A2 = 500;   
        if (rc.ch[2] > 200)
        {
            DartServoWriteUs(2, up_us_A2);    // 摇杆向上：
        }
        else if (rc.ch[2] < -200)
        {
            DartServoWriteUs(2, down_us_A2);  // 摇杆向下：
        }

        // 右摇杆左右控制底座步进电机（USART6: PC6=PUL+, PC7=DIR+）
        if (rc.ch[0] > 30 || rc.ch[0] < -30)
        {
            yaw_stepper.SetSpeed(static_cast<int32_t>(rc.ch[0] * 8000.0f / 660.0f));
        }
        else
        {
            yaw_stepper.Stop();
        }

        break;
    }

    case CONTROL::AUTOAIM:
    {
        break;
    }

    case CONTROL::FIRE_CONTROL:
    {
        ctrl.shooter.DJI_ctrl = true;
        ctrl.shooter.target_speed = static_cast<int32_t>(rc.ch[1] * 4500.f / 660.f);
        ctrl.shooter.target_screw_speed = static_cast<int32_t>(rc.ch[0] * 3000.f / 660.f);

        constexpr uint16_t up_us_A0   = 750;    //右侧舵机，越小向上转越多
        constexpr uint16_t down_us_A0 = 1600;   //右侧舵机，越大向下转越多
        constexpr uint16_t up_us_A1   = 1950;   //左侧舵机，越大向上转越多
        constexpr uint16_t down_us_A1 = 1100;   //左侧舵机，越小向下转越多

        if (rc.ch[2] > 200)
        {
            DartServoWriteUs(0, up_us_A0);    // 摇杆向上：转到上位
            DartServoWriteUs(1, up_us_A1);
        }
         else if (rc.ch[2] < -200)
        {
            DartServoWriteUs(0, down_us_A0);  // 摇杆向下：转到下位
            DartServoWriteUs(1, down_us_A1);    
        }

        constexpr uint16_t up_us_A3   = 1800;    
        constexpr uint16_t down_us_A3 = 850;   
        if (rc.ch[3] > 200)
        {
            DartServoWriteUs(3, up_us_A3);    // 摇杆向上：
        }
        else if (rc.ch[3] < -200)
        {
            DartServoWriteUs(3, down_us_A3);  // 摇杆向下：释放飞镖滑块
        }
        break;
    }

    case CONTROL::RESET:
    {
        break;
    }

    case CONTROL::STOP:
    {
        break;
    }

    default:
        break;
    }

    last_mode = static_cast<int>(ctrl.mode);
}

void RC::Decode()
{
    if (queueHandler == nullptr || *queueHandler == nullptr)
        return;

    uint16_t length = 0;
    pd_Rx = m_uart->Receive(m_frame, length) ? pdTRUE : pdFALSE;
    if (pd_Rx != pdTRUE || length != 18)
        return;

    if ((m_frame[0] | m_frame[1] | m_frame[2] |
        m_frame[3] | m_frame[4] | m_frame[5]) == 0)
        return;

    taskENTER_CRITICAL();
    rc.ch[0] =
        ((m_frame[0] | (m_frame[1] << 8)) & 0x07FF) - 1024;

    rc.ch[1] =
        (((m_frame[1] >> 3) | (m_frame[2] << 5)) & 0x07FF) - 1024;

    rc.ch[2] =
        (((m_frame[2] >> 6) | (m_frame[3] << 2) |
            (m_frame[4] << 10)) & 0x07FF) - 1024;

    rc.ch[3] =
        (((m_frame[4] >> 1) | (m_frame[5] << 7)) & 0x07FF) - 1024;

    for (unsigned i = 0; i < 4; ++i)
    {
        if (rc.ch[i] >= -50 && rc.ch[i] <= 50)
            rc.ch[i] = 0;
    }

    pre_rc.s[0] = rc.s[0];
    pre_rc.s[1] = rc.s[1];

    rc.s[0] = (m_frame[5] >> 6) & 0x03;
    rc.s[1] = (m_frame[5] >> 4) & 0x03;

    pc.x = static_cast<int16_t>(
        m_frame[6] | (m_frame[7] << 8));

    pc.y = static_cast<int16_t>(
        m_frame[8] | (m_frame[9] << 8));

    pc.z = static_cast<int16_t>(
        m_frame[10] | (m_frame[11] << 8));

    pc.press_l = m_frame[12];
    pc.press_r = m_frame[13];

    pc.key_h = m_frame[15];
    pc.key_l = m_frame[14];

    frame_valid = true;
    last_frame_ms = HAL_GetTick();
    taskEXIT_CRITICAL();
}

bool RC::Shift_mode()
{
    return rc.s[0] != pre_rc.s[0] ||
        rc.s[1] != pre_rc.s[1];
}
