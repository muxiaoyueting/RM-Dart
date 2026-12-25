# RM-Dart

基于 STM32F405RG、STM32 HAL 和 FreeRTOS 的 RoboMaster 飞镖机构控制工程，使用 Visual Studio / VisualGDB 构建，提供 VS Code 构建任务。

## 当前功能

- DR16 遥控输入：USART1，100000 波特率。
- 三台 M3508（电调 ID1、ID2、ID3）通过 CAN1 控制，分别用于左右拉伸和丝杆机构。
- PA0～PA3 使用 TIM2_CH1～CH4 输出 50 Hz 舵机 PWM。
- 中上模式手控三台电机及部分舵机，上中模式手控四路舵机。
- 工程保留原有 CAN2、DM 电机、IMU、电源和裁判通信代码；这些代码不表示当前硬件均已接入。

详细接线、拨杆和摇杆映射见 [手动遥控操作说明](手动遥控操作说明.md)。源码和机构参数仍在调试中，不能把本仓库视为已完成整机验证的发布固件。

## 工程目录

| 路径 | 内容 |
|---|---|
| `FreeRTOS.sln` | Visual Studio 解决方案入口 |
| `STM32F405/` | 控制源码、外设驱动封装和 VisualGDB 工程配置 |
| `scripts/build-vscode.ps1` | Debug / Release 构建及固件导出脚本 |
| `.vscode/tasks.json` | VS Code 构建任务 |
| `VSCODE_STLINK_SETUP.md` | 本机搭建与调试说明，路径需按自己的环境调整 |

## 构建

依赖 Windows、Visual Studio C++ 工具、VisualGDB、ARM GNU 工具链及 VisualGDB 的 STM32 BSP（`com.sysprogs.arm.stm32`，工程记录版本为 3.6）。HAL、CMSIS、FreeRTOS、启动文件和链接脚本由外部 BSP 提供，未随仓库复制。

1. 安装工具链和 BSP，打开 `FreeRTOS.sln`，在 VisualGDB 中确认 STM32F405RG 目标及依赖路径。
2. 使用 Visual Studio 构建，或按本机安装位置调整 `scripts/build-vscode.ps1` 中的 MSBuild 和工具链路径。
3. 在工程根目录执行：

   ```powershell
   .\scripts\build-vscode.ps1 -Configuration Debug
   # 或
   .\scripts\build-vscode.ps1 -Configuration Release
   ```

导出文件位于 `build/Debug/` 或 `build/Release/`：`STM32F405.elf`、`STM32F405.bin`、`compile_commands.json`。VS Code 中也可通过 Ctrl+Shift+B 选择构建任务。

个人探针设置、绝对路径配置、IDE 缓存、编译产物和日志由 `.gitignore` 排除；每台电脑需自行配置 VS Code / EmberProbe 的工具链、ELF、探针和 SVD。构建脚本不自动烧录；调试配置中的下载行为需自行确认。

## 使用前确认

- 当前自动发射参数和回零检测尚未配置完成，RESET 未实现主动回零；STOP 不是完整急停。
- 当前未实现遥控掉线停机、CAN 反馈超时停机和丝杆行程限位；位置手控回中后仍可能继续追赶目标并保持力矩。
- 舵机初始化成功后立即输出设定位置，换弹模式中的 PA2 端点包含 500 μs，必须按实际舵机和机构核对。
- `m_status` 根据电流是否变化判断连接状态，可能误报；排查通信应结合 CAN 接收和错误信息。

## 代码许可

本仓库未额外授予统一开源许可证。已有源码中的版权和许可声明保留，STM32 HAL、CMSIS、FreeRTOS 等第三方组件的使用须遵守各自许可证。仓库可访问不等于获得任意复制或再分发授权。
