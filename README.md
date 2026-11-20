# MySee

轻量 Windows 图片/视频数码相框。需求和验收范围见 [需求规格说明书](需求规格说明书.md)，开发阶段见 [工作计划书](工作计划书.md)。

## 当前状态

当前版本为 V0.4.1。x86/x64 主程序均已构建并通过无界面 Media Foundation 解码验证；调试叠层与本阶段记录见 [阶段6报告](reports/阶段6-播放诊断叠层.md)。

## 构建

```powershell
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all
```

需要 WinLibs i686 GCC（当前脚本默认 `D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe`）和 x64 WinLibs GCC 可在 PATH 中找到。Media Foundation 由 Windows 提供；本程序不内置视频解码器。

## 基本操作（首版实现目标）

- 启动参数可指定要浏览的文件夹；未指定时使用当前目录。若扫描目录没有媒体文件，当前版本会直接退出且不弹提示。双击启动的详细方法见 [使用说明](使用说明.md)。
- 按文件名顺序自动轮播 JPEG 图片与布局；坏图会跳过，每种图片布局停留 8 秒。视频播放到文件结尾后继续轮播；只有视频的文件夹会立即开始播放。
- `→`：切换到下一布局；`Space`：切换视频展示；`F`：窗口/全屏；`D`：显示/隐藏调试叠层（人脸检测框、裁剪框、显示帧率、进程 CPU 占用和解码路径提示）；`Esc`：退出。

## 许可和来源

- `third_party/stb_image.h`：Sean Barrett 的 stb 单头文件库，许可文本见 `third_party/STB_LICENSE.txt`。
- `third_party/opencv-lbp/lbpcascade_frontalface.xml`：OpenCV LBP frontal-face cascade，转换工具见 `tools/convert_lbp.py`；模型只作为训练数据参数使用，OpenCV 运行库没有链接进程序。
- `tests/flower.mp4`：Mozilla MDN CC0 视频样例，仅用于本地 Media Foundation 验证，不属于发布资源。
