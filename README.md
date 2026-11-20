# MySee

轻量 Windows 图片/视频数码相框。需求和验收范围见 [需求规格说明书](需求规格说明书.md)，开发阶段见 [工作计划书](工作计划书.md)。

## 当前状态

当前开发版本为 V0.5.4，视频调试文字随帧叠加；数字键设置轮播时间，加入视频音量控制；详见 [阶段10报告](reports/阶段10-调试叠层与幻灯片时长.md) 和 [阶段11报告](reports/阶段11-静音音频与播放时长.md)。V0.5.2 混排静态照片缓存详见 [阶段9报告](reports/阶段9-混排静态照片层缓存.md)。GPU 解码阶段记录见 [阶段7报告](reports/阶段7-GPU硬解与呈现.md)，窗口调整见 [阶段8报告](reports/阶段8-取消窗口置顶.md)。

## 构建

```powershell
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all -OutputRoot build\V0.5.4
```

需要 WinLibs i686 GCC（当前脚本默认 `D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe`）和 x64 WinLibs GCC 可在 PATH 中找到。Media Foundation 由 Windows 提供；本程序不内置视频解码器。

## 基本操作（首版实现目标）

- 启动参数可指定要浏览的文件夹；未指定时使用当前目录。若扫描目录没有媒体文件，当前版本会直接退出且不弹提示。双击启动的详细方法见 [使用说明](使用说明.md)。
- 按文件名顺序自动轮播 JPEG 图片与布局；坏图会跳过，每种图片布局默认停留 5 秒，可用 `1`–`9` 设置，`0` 停止定时轮播。视频单次最长 30 秒，结束后切换下一项；视频声音默认静音。
- `→`：切换到下一布局；`Space`：切换视频展示；`F`：窗口/全屏（非置顶，可被任务管理器覆盖）；`D`：显示/隐藏调试叠层（人脸框、裁剪框、FPS、进程 CPU、视频路径）；主键盘或数字键盘的 `1`–`9` 设置幻灯片停留秒数，`0` 停止自动轮播；`↑` / `↓` 调节视频音量（默认静音）；`Esc`：退出。

GPU 解码探针可通过 `powershell -ExecutionPolicy Bypass -File tools\build_gpu_probe.ps1 -Arch all` 构建；运行 `build\x64\gpu_mf_probe.exe <视频路径>` 可无界面验证 NV12/DXGI 帧、D3D11 缩放呈现和完整解码。

## 许可和来源

- `third_party/stb_image.h`：Sean Barrett 的 stb 单头文件库，许可文本见 `third_party/STB_LICENSE.txt`。
- `third_party/opencv-lbp/lbpcascade_frontalface.xml`：OpenCV LBP frontal-face cascade，转换工具见 `tools/convert_lbp.py`；模型只作为训练数据参数使用，OpenCV 运行库没有链接进程序。
- `tests/flower.mp4`：Mozilla MDN CC0 视频样例，仅用于本地 Media Foundation 验证，不属于发布资源。
