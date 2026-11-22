# MySee 源码结构、map 与函数尺寸分析

分析日期：2026-11-22；工作树版本：V1.2.3 候选（HEAD `9d6af31` 之后的本地状态）。

## 源码结构

| 文件 | 用途 |
|---|---|
| `src/main.c` | Win32 窗口与消息循环、扫描媒体目录、顺序/随机选图、异步图片加载、布局切换、MP4 解码调度、右键菜单、GDI 绘制及调试叠层。 |
| `src/image.c` | 用 stb_image 解码 JPEG，限制输入像素数，将图像缩放到 BGRA 缓存，并调用人脸检测。 |
| `src/face.c` | 读取内嵌 LBP 紧凑模型，扫描并合并候选框；计算尽量填满格子且保留人脸边距的裁剪矩形。 |
| `src/gpu_video.c` | Media Foundation Source Reader 硬件解码路径、D3D11 视频处理和交换链呈现。 |
| `src/audio.c` | Media Foundation 音轨解码、PCM 音量缩放及 Windows 音频缓冲提交。 |
| `src/stb_image.h` | 第三方单头文件 JPEG 解码器；实现编译进 `src/image.c`，不是独立 `.c` 文件。 |
| `include/` | 共享数据结构、布局、视频裁剪、幻灯片控制、随机顺序和 LBP 模型数据等头文件。 |
| `tests/audio_probe.c` | 独立验证 Media Foundation 音频解码与播放缓冲的探针。 |
| `tests/audio_stub.c` | 为不测试音频的单元测试提供空音频接口实现。 |
| `tests/gpu_mf_probe.c` | 创建探针窗口，检查硬件解码标记并验证 GPU 视频样本呈现。 |
| `tests/image_probe.c` | 单张图像解码与人脸结果探针入口。 |
| `tests/image_stub.c` | 为不测试图像解码的测试提供空图像接口实现。 |
| `tests/mf_probe.c` | 使用 Media Foundation Source Reader 检查视频流并读取解码帧。 |
| `tests/test_face_crop_margin.c` | 验证显示格裁剪对人脸框的最小边距。 |
| `tests/test_image_folder.c` | 批量遍历照片，检查解码、人脸保护框和裁剪边距。 |
| `tests/test_layouts.c` | 校验七种布局的格子数量及坐标几何。 |
| `tests/test_photo_order.c` | 校验随机/顺序索引的排列与遍历逻辑。 |
| `tests/test_slide_keys.c` | 校验数字键设置轮播间隔和停止行为。 |
| `tests/test_stretchdibits_y.c` | 用彩色行探针复核 `StretchDIBits` 的非零纵向源坐标行为。 |
| `tests/test_video_crop.c` | 验证视频过度裁剪跳过阈值的边界条件。 |
| `tests/benchmark_jpeg_decode.c` | 对 stb_image 与 WIC 做无界面 JPEG 解码速度对比。 |
| `tools/*.ps1` | 双架构构建、探针编译、回归测试及解码速度基准运行脚本。 |
| `build/V1.2.3/{x86,x64}/MySee.map` | 两架构正式构建的链接映射；`build/analysis/` 是本次生成的无 LTO 函数尺寸诊断构建。 |

所有 `src/*.c` 与 `tests/*.c` 的文件头和函数定义前已增加中文用途注释。`src/main.c` 也按目录扫描、异步照片、视频、幻灯片/菜单、裁剪调试、绘制和窗口入口加了分区标题，便于定位；测试探针中的 stub 函数也有标注。第三方 `stb_image.h` 与版本归档中的历史源码保持原样。

## 正式 map 表

正式构建命令由 `tools/build.ps1` 执行，关键选项是 `-Os -flto -ffunction-sections -fdata-sections`、链接 `--gc-sections --strip-all`。因此 map 可以反映链接地址、PE 节区、运行库导入桩及库成员，但 LTO 把应用函数合并优化，最终 EXE 又去掉符号；当前 map 不能可靠地把应用 `.text` 拆到每个 C 函数。

| 架构 | EXE | map 文件 | `.text` | `.data` | `.rdata` | 其他主要节区 |
|---|---:|---:|---:|---:|---:|---|
| x86 | 115,712 B | 985,782 B | 0x12C00 = 76,800 B | 0x1600 = 5,632 B | 0x2E00 = 11,776 B | `.idata` 6,656 B，`.tls` 512 B，`.rsrc` 1,024 B，`.reloc` 3,584 B，`.bss` 244 B |
| x64 | 113,664 B | 1,490,822 B | 0x12C00 = 76,800 B | 0x1800 = 6,144 B | 0x3200 = 12,800 B | `.pdata` 3,072 B，`.idata` 8,192 B，`.tls` 512 B，`.rsrc` 1,024 B，`.reloc` 512 B，`.bss` 560 B |

`.text` 是按节对齐后的 PE 节区尺寸，包含 CRT、MinGW 运行库/导入桩和程序代码，不能当作 C 代码净体积。EXE 大小还受节区对齐、资源及重定位影响。map 约 0.94/1.42 MiB，是链接诊断文本，不会装入程序。

链接会从 Windows/MinGW 导入库中解析 Win32、Shell、COM、Media Foundation、D3D11、DXGI 和音频 API。map 中 `lib*.a` 的大量 8 字节 `.text` 项通常是 DLL 导入跳板，不是把对应系统 DLL 实现静态打进 EXE；解码和图形系统组件仍由 Windows 提供。

## 函数尺寸实测

为得到可按函数名归属的代码尺寸，我另外用同一源文件、同一 GCC 架构和 `-Os` 建立诊断版：保留 `-ffunction-sections`，关闭 LTO 和 `--strip-all`，链接仍启用 `--gc-sections`。再用对应工具链的 `nm -S --size-sort` 读取每个已输出符号的大小。诊断 EXE 为 x86 **323,991 B**、x64 **320,006 B**，它们不是发布产物；关闭 LTO 改变了内联和跨文件优化，所以表格是“诊断构建中可单独命名的函数机器码尺寸”，不能误读为发布 EXE 中逐函数的精确占用。函数被内联、被未启用的条件编译分支排除或被链接器回收时记为“未单独生成”。`face_detect` / `open_video` / `read_video` / `release_video` 的重复定义来自互斥的条件编译分支，表内只列正式构建启用的路径。

| 源文件 | 函数 | x86 | x64 |
|---|---|---:|---:|
| `src/audio.c` | `audio_adjust_volume` | 56 B | 64 B |
| `src/audio.c` | `audio_start` | 144 B | 128 B |
| `src/audio.c` | `audio_stop` | 112 B | 112 B |
| `src/audio.c` | `audio_worker` | 1,888 B | 1,680 B |
| `src/audio.c` | `fill_pcm` | 396 B | 432 B |
| `src/audio.c` | `scale_pcm` | 68 B | 80 B |
| `src/face.c` | `face_detect` | 4,180 B | 3,104 B |
| `src/face.c` | `face_layout_crop` | 2,328 B | 1,616 B |
| `src/face.c` | `rectsum` | 44 B | 48 B |
| `src/face.c` | `rectsum64` | 未单独生成 | 未单独生成 |
| `src/face.c` | `u16` | 未单独生成 | 未单独生成 |
| `src/face.c` | `u32` | 未单独生成 | 未单独生成 |
| `src/gpu_video.c` | `ensure_processor` | 未单独生成 | 未单独生成 |
| `src/gpu_video.c` | `ensure_target` | 424 B | 384 B |
| `src/gpu_video.c` | `gpu_video_begin_frame` | 136 B | 112 B |
| `src/gpu_video.c` | `gpu_video_draw_sample` | 1,260 B | 1,216 B |
| `src/gpu_video.c` | `gpu_video_error_step` | 未单独生成 | 未单独生成 |
| `src/gpu_video.c` | `gpu_video_get_dc` | 88 B | 96 B |
| `src/gpu_video.c` | `gpu_video_init` | 460 B | 480 B |
| `src/gpu_video.c` | `gpu_video_last_error` | 未单独生成 | 未单独生成 |
| `src/gpu_video.c` | `gpu_video_open_reader` | 660 B | 608 B |
| `src/gpu_video.c` | `gpu_video_present` | 84 B | 80 B |
| `src/gpu_video.c` | `gpu_video_reader_hardware_mft_marked` | 未单独生成 | 未单独生成 |
| `src/gpu_video.c` | `gpu_video_ready` | 36 B | 48 B |
| `src/gpu_video.c` | `gpu_video_shutdown` | 216 B | 240 B |
| `src/gpu_video.c` | `release_target` | 76 B | 96 B |
| `src/gpu_video.c` | `release_vp` | 96 B | 112 B |
| `src/image.c` | `downsample_bgra` | 未单独生成 | 未单独生成 |
| `src/image.c` | `image_free` | 52 B | 48 B |
| `src/image.c` | `image_load` | 1,728 B | 1,280 B |
| `src/main.c` | `accept_photo_results` | 536 B | 544 B |
| `src/main.c` | `advance_slide` | 216 B | 224 B |
| `src/main.c` | `change_folder` | 552 B | 512 B |
| `src/main.c` | `choose_folder` | 188 B | 176 B |
| `src/main.c` | `commit_slide_transition` | 308 B | 304 B |
| `src/main.c` | `dispatch_menu_command` | 未单独生成 | 未单独生成 |
| `src/main.c` | `draw_bitmap` | 未单独生成 | 未单独生成 |
| `src/main.c` | `draw_face_debug` | 未单独生成 | 未单独生成 |
| `src/main.c` | `draw_stats` | 1,000 B | 624 B |
| `src/main.c` | `endswith` | 76 B | 80 B |
| `src/main.c` | `find_nth` | 60 B | 64 B |
| `src/main.c` | `fit_crop_to_cell` | 248 B | 192 B |
| `src/main.c` | `folder_browse_callback` | 60 B | 48 B |
| `src/main.c` | `free_photo_result` | 未单独生成 | 未单独生成 |
| `src/main.c` | `free_pictures` | 48 B | 64 B |
| `src/main.c` | `ft_value` | 未单独生成 | 未单独生成 |
| `src/main.c` | `hold_video_frame` | 68 B | 80 B |
| `src/main.c` | `item_compare` | 32 B | 16 B |
| `src/main.c` | `load_pictures` | 未单独生成 | 未单独生成 |
| `src/main.c` | `open_software_video` | 616 B | 576 B |
| `src/main.c` | `open_video` | 296 B | 320 B |
| `src/main.c` | `paint` | 未单独生成 | 未单独生成 |
| `src/main.c` | `paint_items` | 2,104 B | 1,936 B |
| `src/main.c` | `parse_folder_arg` | 未单独生成 | 未单独生成 |
| `src/main.c` | `path_copy` | 44 B | 48 B |
| `src/main.c` | `path_join` | 120 B | 112 B |
| `src/main.c` | `photo_loader` | 268 B | 272 B |
| `src/main.c` | `picture_crop_for_cell` | 未单独生成 | 未单独生成 |
| `src/main.c` | `read_video` | 未单独生成 | 未单独生成 |
| `src/main.c` | `reap_photo_threads` | 72 B | 80 B |
| `src/main.c` | `release_video` | 120 B | 144 B |
| `src/main.c` | `request_pictures` | 124 B | 128 B |
| `src/main.c` | `scan_dir_into` | 276 B | 288 B |
| `src/main.c` | `scan_folder` | 116 B | 128 B |
| `src/main.c` | `select_layout` | 未单独生成 | 未单独生成 |
| `src/main.c` | `set_fullscreen` | 208 B | 176 B |
| `src/main.c` | `set_slide_interval` | 80 B | 64 B |
| `src/main.c` | `show_context_menu` | 未单独生成 | 未单独生成 |
| `src/main.c` | `start_photo_request` | 376 B | 384 B |
| `src/main.c` | `toggle_photo_order` | 300 B | 304 B |
| `src/main.c` | `toggle_video_mode` | 未单独生成 | 未单独生成 |
| `src/main.c` | `trace_face_command` | 未单独生成 | 未单独生成 |
| `src/main.c` | `trace_face_rect` | 未单独生成 | 未单独生成 |
| `src/main.c` | `trace_face_write` | 未单独生成 | 未单独生成 |
| `src/main.c` | `video_crop_too_severe_for_layout` | 260 B | 208 B |
| `src/main.c` | `wWinMain` | 1,196 B | 1,168 B |
| `src/main.c` | `wait_photo_threads` | 未单独生成 | 未单独生成 |
| `src/main.c` | `wndproc` | 3,404 B | 3,152 B |

诊断版中体积最大的应用函数：`face_detect`（x86 4,180 B / x64 3,104 B）、`wndproc`（3,404 / 3,152 B）、`face_layout_crop`（2,328 / 1,616 B）、`paint_items`（2,104 / 1,936 B）、`audio_worker`（1,888 / 1,680 B）、`image_load`（1,728 / 1,280 B）、`gpu_video_draw_sample`（1,260 / 1,216 B）。此外，stb_image 的内部解码函数在符号表中以 `stbi__*` 命名；它们的尺寸不能归入某个公开 `image.c` 函数名，仍属于图像模块。

## 后续维护

- 日常正式编译：`powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all -OutputRoot build\V1.2.3`
- 正式 EXE 和 map：`build/V1.2.3/x86/`、`build/V1.2.3/x64/`。
- 本次函数尺寸诊断产物：`build/analysis/x86/`、`build/analysis/x64/`；这些属于本地分析构建，不是发布文件。
- 项目构建时启用 LTO；若需要可复核的每函数体积，应生成单独的无 LTO、保留符号诊断构建，并连同架构和选项一起报告。
