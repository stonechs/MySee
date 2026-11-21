# MySee

轻量 Windows 图片/视频数码相框。需求和验收范围见 [需求规格说明书](需求规格说明书.md)，开发阶段见 [工作计划书](工作计划书.md)。

## 当前状态

当前版本为 V1.1.6，补充 `StretchDIBits` top-down DIB 非零源坐标的兼容说明，并加入无窗口 GDI 行序回归探针；程序绘制逻辑不变。详见 [阶段20报告](reports/阶段20-GDI坐标兼容说明与回归.md) 和 [阶段19报告](reports/阶段19-GDI裁剪坐标修正.md)。V1.1.4 的切换期间保留画面功能见 [阶段18报告](reports/阶段18-无黑屏切换与视频保持.md)。此前的人脸保护框调整见 [阶段15报告](reports/阶段15-高像素照片与后台加载.md)、[阶段16报告](reports/阶段16-人脸保护框留边.md) 和 [阶段17报告](reports/阶段17-显示像素留边校准.md)。

## 构建

```powershell
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all -OutputRoot build\V1.1.6
```

需要 WinLibs i686 GCC（当前脚本默认 `D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe`）和 x64 WinLibs GCC 可在 PATH 中找到。Media Foundation 由 Windows 提供；本程序不内置视频解码器。

## 基本操作（首版实现目标）

- 启动参数可指定要浏览的文件夹；未指定时使用当前目录。若扫描目录没有媒体文件，当前版本会直接退出且不弹提示。双击启动的详细方法见 [使用说明](使用说明.md)。
- 按文件名顺序自动轮播 JPEG 图片与七种布局：单图、双图、四宫格、一大两小、不对称四图、三竖条和五竖条；照片解码和人脸检测在后台进行，界面仍可响应按键。支持最多 64MP 的 JPEG 输入，显示缓存会把最长边缩到 2560 像素以控制内存；坏图会跳过。每种图片布局默认停留 5 秒，可用 `1`–`9` 设置，`0` 停止定时轮播。视频单次最长 30 秒，结束后切换下一项；视频声音默认静音。
- 人脸保护裁剪会尽量在合并保护框四周留下至少 16 个显示像素的边界，并按照片缩放比例换算裁剪余量；空间不足时优先完整保留保护框。
- `→`：切换到下一布局；`Space`：切换视频展示；`F`：窗口/全屏（非置顶，可被任务管理器覆盖）；`D`：显示/隐藏调试叠层（人脸框、裁剪框、FPS、进程 CPU、视频路径）；主键盘或数字键盘的 `1`–`9` 设置幻灯片停留秒数，`0` 停止自动轮播；`↑` / `↓` 调节视频音量（默认静音）；`Esc`：退出。

GPU 解码探针可通过 `powershell -ExecutionPolicy Bypass -File tools\build_gpu_probe.ps1 -Arch all` 构建；运行 `build\x64\gpu_mf_probe.exe <视频路径>` 可无界面验证 NV12/DXGI 帧、D3D11 缩放呈现和完整解码。

## 许可和来源

- `third_party/stb_image.h`：Sean Barrett 的 stb 单头文件库，许可文本见 `third_party/STB_LICENSE.txt`。
- `third_party/opencv-lbp/lbpcascade_frontalface.xml`：OpenCV LBP frontal-face cascade，转换工具见 `tools/convert_lbp.py`；模型只作为训练数据参数使用，OpenCV 运行库没有链接进程序。
- `tests/flower.mp4`：Mozilla MDN CC0 视频样例，仅用于本地 Media Foundation 验证，不属于发布资源。
