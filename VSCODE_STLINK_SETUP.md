# F405 工程的 VS Code / ST-Link 配置检查

检查日期：2026-12-16。

## 原因与结果

此工程是 STM32F405RG 的 Visual Studio + VisualGDB C/C++ 工程，入口为 FreeRTOS.sln / STM32F405/STM32F405.vcxproj。它没有 CMakeLists.txt、CubeMX .ioc 或工程级 VS Code 配置。直接在 VS Code 打开后，Microsoft C/C++ 继承了用户全局的桌面 MinGW g++ / windows-gcc-x64 配置，未获得 STM32F405xx、ARM 编译参数和外部 VisualGDB BSP 头文件目录。STM32Cube 扩展还记录了 Cannot configure code indexing until an active project is set；该扩展没有可识别的 Cube 工程，不能从这里获得本工程的构建信息。

本机 BSP 位于 C:/Users/19060/AppData/Local/VisualGDB/EmbeddedBSPs/arm-eabi/com.sysprogs.arm.stm32，编译器为 C:/SysGCC/arm-eabi/bin 下的 GCC 10.3.1，使用 Cortex-M4、soft float ABI。继续使用原 VisualGDB 工程构建，没有移植到 CMake，也没有修改控制源码、引脚、时钟、RTOS 移植层或 ABI。

已增加 .vscode/settings.json、c_cpp_properties.json、tasks.json、launch.json、stlink-f405.cfg 和 scripts/build-vscode.ps1。C/C++ 使用真实编译响应文件产生的 compile_commands.json；关闭本工程的 STM32Cube clangd，避免另一套语言服务给出无项目的诊断。现场已看到 VS Code 状态栏为 0 错误、0 警告，STM32F405.cpp 头文件红线消失。

EmberProbe 原选中 VisualGDB/Debug/PreviousBinaryVersions/_Auto0.vgdb.elf，是历史备份。VisualGDB 的当前主产物实际名为 VisualGDB/Debug/STM32F405（无扩展名，内容是 ARM ELF），自动扫描 .elf 时容易只找到备份。构建脚本将最新主产物复制到 build/Debug/STM32F405.elf，已通过界面将 EmberProbe 选择切换到此文件；没有烧录。

## 编译

VS Code 打开包含 FreeRTOS.sln 的 RCS_code 根目录，Ctrl+Shift+B 选择 STM32F405: Build Debug (VisualGDB)。不要选择用户全局 Build active C++ file 的 MinGW 单文件任务。

也可以运行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/build-vscode.ps1 -Configuration Debug
```

脚本先调用 MSBuild/VisualGDB，成功后复制当前 ELF/BIN，并从实际 .gcc.rsp 文件更新编译数据库。源码编译失败时脚本返回失败，不更新输出副本。修改源码后必须重新构建，才能让采样 ELF 与下载固件匹配。

输出为 build/Debug/STM32F405.elf、STM32F405.bin、compile_commands.json。Release 任务与脚本参数已提供，但本次只验证 Debug。工具链/BSP 是本机外部依赖，换电脑后需要安装 VisualGDB、对应 BSP 和 SysGCC，并调整路径。

## ST-Link / EmberProbe

EmberProbe 选择：

- ELF：E:/RM/dart/demo/RCS_code_copy/RCS_code/build/Debug/STM32F405.elf。
- 调试器：OpenOCD 自带 interface/stlink.cfg。
- 目标：target/stm32f4x.cfg。

不要套用 H723 的配置或 ELF。本次已有芯片信息日志确认 ST-Link V2、Cortex-M4、IDCODE 0x100F6413 和 SWD 连接成功。请求 2000 kHz 而采用 1800 kHz 是适配器正常选择可用频率。DEPRECATED 字段提示不等同于烧录失败。读取 0xE0042004 失败是芯片信息查询中的单项读取失败；该次识别仍返回芯片身份和 running 状态，不能仅凭这一条判断整个连接失败。如果烧录或采样也失败，需要另行检查对应操作的完整日志。

EmberProbe 的内置 OpenOCD 使用其内置 stlink.cfg。VS Code 新增的 Cortex-Debug 配置使用本机外部 OpenOCD 0.12.0，其 interface/stlink.cfg 是 HLA 后端，所以 .vscode/stlink-f405.cfg 显式使用 hla_swd。不要把这两套不同版本的后端参数混在一起。

STM32F405: ST-Link Debug 的 F5 会先构建，再下载并停在 main；STM32F405: ST-Link Attach (No Download) 不下载，附加调试仍可能暂停目标。不要同时打开 VisualGDB、Cortex-Debug 和 EmberProbe 让它们争用同一探针。

当前刚重新构建的固件没有下载到目标。切换 ELF 不会更新板上程序，因此尚不能宣称此 ELF 已与板上固件匹配；正式采样需确认目标运行的是同一份产物。

## 验证与剩余警告

已用 MSBuild 完整 Rebuild Debug 成功（退出码 0），95 个编译单元；原有 58 条编译警告仍保留，主要在 judgement.h/.cpp 的 packed、NULL 及字符串用法和外部 BSP。日志 vscode-rebuild-check.log。生成的 ELF 为 ARM ELF32、little endian、soft-float ABI；当前 BIN 为 61964 字节。随后 VS Code 构建脚本也实际运行成功。

编辑器显示 0 警告与编译器的 58 条警告是两个不同结果。本次没有通过隐藏编译警告或改协议数据布局来消除提示。没进行下载、复位、硬件单步或控制功能验收。
