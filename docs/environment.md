# 已验证构建环境

最后验证：2026-11-20

- x86：`D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe`，MinGW-W64 GCC 16.2.0，i686 UCRT POSIX/DWARF。
- x64：`gcc`（当前 PATH），MinGW-W64 GCC 16.2.0，x86_64 UCRT POSIX/SEH。
- Windows Media Foundation、D3D11、DXGI、WinMM 使用系统 SDK 导入库；播放器和编解码实现由 Windows 提供。
- 验证构建命令：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all -OutputRoot build\V1.1.4`。
- V1.1.4 构建已验证 x86/x64 PE 类型及 EXE 大小；无界面回归结果见 [阶段18报告](../reports/阶段18-无黑屏切换与视频保持.md)。
