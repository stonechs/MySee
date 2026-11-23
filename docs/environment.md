# 已验证构建环境

最后验证：2026-11-23

- x86：`D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe`，MinGW-W64 GCC 16.2.0，i686 UCRT POSIX/DWARF。
- x64：`gcc`（当前 PATH），MinGW-W64 GCC 16.2.0，x86_64 UCRT POSIX/SEH。
- 2026-11-23 检查 `build/V1.2.3` 正式 EXE 导入表：x86/x64 都导入 `api-ms-win-crt-*.dll` 组以及 Windows 系统 DLL（Kernel32、User32、GDI32、Shell32、OLE32、D3D11、DXGI、Media Foundation、WinMM）。没有发现 `VCRUNTIME140.dll` 或 `libwinpthread-1.dll`。构建参数中 x86 为 `-static-libgcc` 并静态链接 winpthread，x64 为 `-static`；这没有消除 UCRT 的系统导入。
- 因此，正式 EXE 不是完全无 DLL 依赖；Windows 10/11 自带 UCRT，较旧 Windows 需有对应 UCRT 更新/运行库。Media Foundation、D3D 等导入也由 Windows 提供。
- Windows Media Foundation、D3D11、DXGI、WinMM 使用系统 SDK 导入库；播放器和编解码实现由 Windows 提供。
- Crinkler 3.0b、Visual Studio 2022 Build Tools 17.14.45 / MSVC 14.44.35207 和 Windows 10 SDK 10.0.26100.0 用于附加 x86 构建。`tools\build.ps1 -Arch all` 或 `-Arch x86` 会生成 `x86-crinkler\MySee.exe`；`-Arch x64` 只生成 GCC x64。Crinkler 版静态链接 MSVC CRT 代码，并由 Crinkler 默认导入系统 `msvcrt.dll` 补充基础 CRT 函数；`STBI_NO_THREAD_LOCALS` 用于去除 Crinkler 不支持的 EXE TLS 目录访问。本机后台文件夹选择冒烟通过。
- V1.1.4 构建已验证 x86/x64 PE 类型及 EXE 大小；无界面回归结果见 [阶段18报告](../reports/阶段18-无黑屏切换与视频保持.md)。
- 阶段28（2026-11-23）：Crinkler 3.0b、Visual Studio 2022 Build Tools 17.14.45 / MSVC 14.44.35207 和 Windows 10 SDK 10.0.26100.0 已验证可构建 x86。`tools/build_crinkler.ps1 -OutputRoot build/V1.2.3` 实测产物 27,543 B；常规 GCC x86/x64 分别 115,712/113,664 B。Crinkler 导入清单无 UCRT API Set/VCRUNTIME，基础 CRT 符号由系统 `msvcrt.dll` 提供。空目录、L 键选择目录、右键菜单及 JPEG+MP4 样例目录 8 秒存活测试通过；详情见阶段28报告。
