# MySee

轻量 Windows 图片/视频数码相框。需求和验收范围见 [需求规格说明书](需求规格说明书.md)，开发阶段见 [工作计划书](工作计划书.md)。

## 当前状态

当前正式版本为 V2.0。除常规 x86/x64 版本外，另提供使用 Crinkler 3.0b、32 MB 哈希表构建的紧凑 x86 版本。三个交付件及实测大小、校验值和后台测试见 [V2.0 发布记录](reports/V2.0-发布记录.md)。文件夹选择改进见[阶段25报告](reports/阶段25-文件夹选择与右键菜单.md)、[阶段26报告](reports/阶段26-文件夹选择框冒烟修复.md)和[阶段27报告](reports/阶段27-旧式原生文件夹选择框.md)。视频裁剪策略见[阶段23报告](reports/阶段23-视频过度裁剪跳过.md)，GDI 行序和坐标兼容说明见[阶段20报告](reports/阶段20-GDI坐标兼容说明与回归.md)及[阶段19报告](reports/阶段19-GDI裁剪坐标修正.md)。

源码文件职责、正式 map 节区和无 LTO 诊断构建的函数尺寸见[源码与体积分析](docs/source_code_overview.md)。

编译体积候选项的双架构实测、运行库依赖对比和后续优化方向见[体积优化复核](docs/size_optimization_audit.md)。

WIC 与 stb_image 的 JPEG 解码速度实测见[解码基准报告](docs/wic_stb_decode_benchmark.md)，可用 `tools\benchmark_jpeg_decode.ps1` 复跑。

## 构建

```powershell
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all -OutputRoot build\V2.0
```

需要 WinLibs i686 GCC（当前脚本默认 `D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe`）和 PATH 中的 x64 WinLibs GCC。`-Arch all` 或 `-Arch x86` 会额外使用 Crinkler 3.0b 和 Visual Studio 2022 C++ x86 工具链生成 `x86-crinkler\MySee.exe`，默认 `/HASHSIZE:32`；要求 VS C++ x86/x64 Build Tools 和 Windows 10 SDK。Crinkler 版对 stb_image 禁用未使用的线程局部配置变量，使用静态 CRT 代码及系统 `msvcrt.dll` 基础函数。`-Arch x64` 只构建常规 x64。Media Foundation 由 Windows 提供；程序不内置视频解码器。

## 基本操作（首版实现目标）

- 启动参数可指定要浏览的文件夹；未指定时使用当前目录。如果启动目录没有图片，会弹出文件夹选择框；按 `L` 可随时更换播放文件夹。双击启动的详细方法见 [使用说明](使用说明.md)。
- 按文件名顺序自动轮播 JPEG 图片与七种布局：单图、双图、四宫格、一大两小、不对称四图、三竖条和五竖条；按 `Q` 可切换顺序或随机选图，随机模式按一轮不重复的打乱顺序播放。照片解码和人脸检测在后台进行，界面仍可响应按键。支持最多 64MP 的 JPEG 输入，显示缓存会把最长边缩到 2560 像素以控制内存；坏图会跳过。每种图片布局默认停留 5 秒，可用 `1`–`9` 设置，`0` 停止定时轮播。视频单次最长 30 秒，结束后切换下一项；视频声音默认静音。
- 人脸保护裁剪会尽量在合并保护框四周留下至少 16 个显示像素的边界，并按照片缩放比例换算裁剪余量；空间不足时优先完整保留保护框。
- `→`：切换到下一布局；`Space`：切换视频展示；`Q`：切换随机/顺序选图；`L`：选择播放文件夹；右键打开菜单，可切换全屏/随机模式，并选择布局和幻灯片时间；`F`：窗口/全屏（非置顶，可被任务管理器覆盖）；`D`：显示/隐藏调试叠层（人脸框、裁剪框、FPS、进程 CPU、视频路径）；主键盘或数字键盘的 `1`–`9` 设置幻灯片停留秒数，`0` 停止自动轮播；`↑` / `↓` 调节视频音量（默认静音）；`Esc`：退出。

GPU 解码探针可通过 `powershell -ExecutionPolicy Bypass -File tools\build_gpu_probe.ps1 -Arch all` 构建；运行 `build\x64\gpu_mf_probe.exe <视频路径>` 可无界面验证 NV12/DXGI 帧、D3D11 缩放呈现和完整解码。

## 许可和来源

- `src/stb_image.h`：Sean Barrett 的 stb 单头文件库，许可证文本见 `src/STB_LICENSE.txt`。
- OpenCV LBP 原始模型和转换后的二进制保存在本地忽略目录 `ref/third_party/`、`ref/model/`；运行时使用已嵌入 `include/lbp_model.h` 的紧凑模型，不链接 OpenCV 运行库。
- `tests/flower.mp4`：Mozilla MDN CC0 视频样例，仅用于本地 Media Foundation 验证，不属于发布资源。
