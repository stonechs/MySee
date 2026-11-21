# 阶段20：GDI 坐标兼容说明与回归

日期：2026-11-20
版本：V1.1.6

## 本阶段内容

- 在 `src/main.c` 的 `draw_bitmap` 旁补充详细注释：JPEG 解码后的 BGRA 缓冲区保持自上而下，`biHeight` 为负；当前 Windows `StretchDIBits` 部分源矩形路径对非零 `ySrc` 的实际行为与公开的 top-down 原点说明不一致，因此用 `sh - crop.bottom` 兼容实测行为。注释要求未来改动重新验证裁剪路径，并避免仅凭整图 `(0,0)` 绘制判断源坐标。
- 新增 `tests/test_stretchdibits_y.c`，用红、绿、蓝、黄四行图案验证正/负 `biHeight` 的整图行序，并断言本机 top-down 部分裁剪行为。
- 没有修改绘制算法或图像缓冲区方向，也没有增加逐帧或逐图处理。

## 环境与验证

- Windows：10.0.19045.0。
- 编译器：x86 WinLibs GCC 16.2.0（D:\tools\winlibs-i686）；x64 WinLibs GCC 16.2.0（PATH）。
- 发布构建：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all -OutputRoot build\V1.1.6`；x86、x64 均成功。
- 布局单测：x86、x64 均通过，七种布局边界连续且无缝。
- 人脸裁剪留边单测：x86、x64 均通过，包含 16 显示像素留边、边缘人脸及窄格回退场景。
- JPEG 文件夹无窗口测试：x86 12/12、x64 12/12 解码成功；12/12 检出一个保护框且 `margin16=yes`，最多同时保留五张缓存。
- GDI 探针：x86、x64 均通过。top-down 源图的测试行序为红、绿、蓝、黄；将上半部 `[0,2)` 裁剪到 4 行时，传 `ySrc=0` 得到蓝、蓝、黄、黄，传 `ySrc=2` 得到红、红、绿、绿。结果复现了当前 Windows 上非零源矩形的纵向偏移行为。
- 构建与以上回归均为无窗口测试；未做桌面视觉验收或视频端到端测试。

## 发布产物

| 架构 | EXE 大小 | SHA-256 | 与 V1.1.5 |
|---|---:|---|---|
| x86 | 108,032 bytes | `734F6ADDA73291FE6E30E4956E1D1CE3FD673A1B13344A4560EFB704B88B3383` | 字节完全相同 |
| x64 | 107,008 bytes | `54F641230403AA35C00C942F9EA9ECFF2985EC1381281F50C32B688B2E4DEFAE` | 字节完全相同 |

产物路径：`build/V1.1.6/x86/MySee.exe`、`build/V1.1.6/x64/MySee.exe`。本版本只有注释与测试工具变化，因此正式程序二进制与 V1.1.5 完全一致。

## 阶段结论

双架构重编译及无窗口回归通过；本阶段记录了当前 Windows 兼容行为并增加可重复探针，没有更改运行时行为。阶段提交与标签在本报告归档时登记。
