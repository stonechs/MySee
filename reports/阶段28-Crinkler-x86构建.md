# 阶段28：Crinkler x86 构建与后台回归

日期：2026-11-23

基于：V1.2.3（本地验证，未发布）

## 阶段结论

Crinkler x86 版本已通过构建和当前可自动化的后台交互回归。此前按 `L` 确认目录后崩溃的问题已定位并规避。当前阶段产物位于 `build/V1.2.3/x86-crinkler/MySee.exe`，不是正式发布版本；尚未做前台视觉验收。

## 真实文件大小

| 产物 | 架构 | 实测大小 | 对比 |
|---|---:|---:|---:|
| GCC 常规版 | x86 | 115,712 B | 基准 |
| Crinkler 版 | x86 | 27,543 B | 比常规 x86 小 88,169 B，减少 76.19% |
| GCC 常规版 | x64 | 113,664 B | Crinkler 不构建 x64 |

Crinkler 最终输出日志还报告：压缩后 Code/Data/Text 合计 26,165.99 B（模型估算）；实际压缩总段 26,834 B；最终 EXE 27,543 B。各数值是 Crinkler 的不同阶段统计，不能把模型估算当作文件实测。

## 模块和依赖开销

- Crinkler 链接时报告未压缩 Code 39,548 B、Data 9,588 B、Text 897 B、未初始化区 20,847 B。这是合并后的段统计，不是各 `.c` 文件独立的贡献；LTO/COMDAT 合并和压缩使源码模块无法从最终 EXE 唯一拆分归因。
- Crinkler 打印的导入符号文本共 821 B；其中系统 `msvcrt.dll` 导入 `_lrotl`、`_wassert`、`abs`、`calloc`、`fabs`、`free`、`malloc`、`memcpy`、`memset`、`qsort`、`wcslen`。其它导入来自 Windows 的 Kernel32、User32、GDI32、Shell32、combase、D3D11、DXGI、Media Foundation、WinMM 和 NTDLL。
- 清单没有 UCRT API Set 或 VCRUNTIME 导入。MSVC `/MT` 静态链接其余 C 运行库代码；Crinkler 默认将少量基础 CRT 符号导入 Windows 系统 `msvcrt.dll`。这与完全不依赖运行库 DLL 不同。
- 正常 GCC x86/x64 EXE 实测分别 115,712/113,664 B；其导入表包含 UCRT API Set。系统媒体、图形和音频 API 由 Windows DLL 提供，程序不携带这些系统组件。

## 崩溃根因与修复

早期自定义入口版可以链接，但按 `L` 键确认文件夹会出现 `0xC0000005`。Crinkler 输出没有 PE TLS Directory；MSVC 编译的 stb_image 默认使用 `__declspec(thread)` 存储配置状态，执行路径触发该 TLS 访问后崩溃。MySee 当前未调用 stb_image 的线程局部配置 setter，因此构建时定义 `STBI_NO_THREAD_LOCALS`、使用进程级配置状态即可规避。应用代码仍由 `CrinklerEntry` 直接调用 `wWinMain`，且 MSVC 静态 CRT 其余实现参与链接。

完整链接静态 UCRT/VCRuntime 并启用 `/NODEFAULTLIB` 的实验超过 Crinkler 单 Code part 的 64 KiB 限制，因此不采用。早期 GCC 对象直连 Crinkler 也不能解析 MinGW/UCRT 运行库符号。常规 MSVC `/MD` 对照可运行但引入 VCRUNTIME/UCRT DLL，不作为此压缩版方案。

## 构建和验证

- Crinkler 3.0b；Visual Studio 2022 Build Tools 17.14.45 / MSVC 14.44.35207；Windows SDK 10.0.26100.0。
- 命令：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\build_crinkler.ps1 -OutputRoot build\V1.2.3`。
- 编译选项包含 `/O1 /Gy /Gw /GS- /Zl /MT /DSTBI_NO_THREAD_LOCALS`；链接使用 SLOW、10 次排序、32 MiB 哈希表、100 次哈希尝试和 CALLS 转换。`/PRINT:IMPORTS` 输出依赖清单。
- 直接针对 Crinkler x86 和常规 x64 运行 `tools\test_folder_picker_smoke.ps1 -BuildRoot build\V1.2.3 -UseCrinkler`：空目录启动后取消、`L` 键打开并确认文件夹、右键打开并关闭菜单，x86/x64 均通过。
- 先前对相同 no-TLS Crinkler 产物的样例目录隐藏运行观察 8 秒未崩溃；这是进程存活检查，不等同于视频解码画面、声音或流畅度验收。尚未做桌面视觉验收。

## 构建入口和后续

`tools\build.ps1 -Arch all` 或 `-Arch x86` 在普通构建后附加生成 `x86-crinkler\MySee.exe`；`-Arch x64` 不构建 Crinkler。Crinkler 单独构建命令可避免重编常规版本。下一阶段可由用户检查此文件夹中的实际显示效果，再决定是否把它作为发行选项。
