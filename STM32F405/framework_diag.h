#pragma once
#include <stdint.h>

struct FrameworkDiagnostics
{
    uint32_t fault_code = 0, fault_line = 0;
    const char* fault_file = nullptr;
    char fault_task[16] = {};
    uint32_t task_create_ok_mask = 0;
    uint32_t task_cycles[5] = {};
    uint32_t heap_free_bytes = 0;
    uint32_t stack_free_words[5] = {};
};
extern volatile FrameworkDiagnostics framework_diag;
#ifdef __cplusplus
extern "C" {
#endif
void FrameworkFail(uint32_t code, const char* file, unsigned line);
#ifdef __cplusplus
}
#endif
// Faults: 1=assert, 2=stack overflow, 3=allocation, 4=task creation,
// 5=scheduler returned, 6=HAL initialization, 7=invalid configuration.
