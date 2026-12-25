#pragma once
#include <cstdint>

bool DartServoInit(const uint16_t initial_us[4]);// 初始化舵机，传入初始脉宽（微秒）
bool DartServoWriteUs(unsigned id, uint16_t pulse_us);// 写入舵机脉宽（微秒）
bool DartServoIsReady();// 检查舵机是否初始化完成