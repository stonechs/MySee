# 阶段 7：Media Foundation + D3D11 GPU 视频路径

版本：V0.5.0  
开发分支：`feature/v0.5.0-d3d-video`，从 `V0.4.0` 标签创建  
日期：2026-11-19  
测试系统：Windows 10 Pro 10.0.19045，Intel UHD Graphics，驱动 31.0.101.4338

## 实现

- 初始化 D3D11 硬件设备、`IMFDXGIDeviceManager`、GDI 兼容 DXGI swap chain 和 D3D11 Video Processor。
- 为 Media Foundation Source Reader 设置 `MF_SOURCE_READER_D3D_MANAGER`、启用硬件 MFT、明确保持 DXVA 开启，并将输出格式设为 NV12。
- 视频帧由 `IMFDXGIBuffer` 作为 GPU 纹理读取；D3D11 Video Processor 在 GPU 完成颜色转换、居中裁切和缩放，直接写入 swap chain。视频帧不转成 RGB32、不复制到 CPU 像素缓冲。
- JPEG 图片与人脸诊断继续用 GDI 绘制到 DXGI back buffer 的 DC 上，保留原有五种布局和照片/视频混排。
- D3D 初始化、Source Reader 建立、GPU 解码读取或视频处理失败时，回退到原来的 Media Foundation RGB32 + GDI 路径；运行中回退会从当前视频开头重新播放。
- D 键保留人脸框/裁剪诊断，并显示呈现 FPS、进程 CPU 使用率和当前视频路径状态。

## 实测构建体积

| 架构 | 主程序 EXE | 102,400 bytes 目标 | 模块增量实测 |
|---|---:|---|---|
| x86 | 98,304 bytes（96.0 KiB） | 达成，余 4,096 bytes | JPEG 50,688；LBP 运行时与模型 11,776；Media Foundation + D3D 7,680 |
| x64 | 98,816 bytes（96.5 KiB） | 达成，余 3,584 bytes | JPEG 50,176；LBP 运行时与模型 10,752；Media Foundation + D3D 7,680 |

`objdump -p` 检查 x64 导入表，D3D11、DXGI、Media Foundation 和其余项目依赖均为 Windows 系统组件；没有新增第三方 DLL。模块增量通过 `tools/measure_modules.ps1 -Arch all` 的开关构建实测。

## 无界面验证

探针：`tools/build_gpu_probe.ps1 -Arch all` 生成 x86/x64 `gpu_mf_probe.exe`。探针创建隐藏窗口，不显示界面。

- `tests/flower.mp4`：x86/x64 均读取 150 帧到 EOF；全部 150 帧都支持 `IMFDXGIBuffer`；D3D11 Video Processor 对每帧执行缩放呈现；时间戳单调。当前两架构耗时分别约 4.55 秒、4.31 秒。
- 用户本地 `build/x64/VID_20181028_113013.mp4`：x86/x64 均读取 542 帧到 EOF；全部帧为 DXGI surface，时间戳单调，输出 NV12 1920×1080；耗时约 16.89 秒、16.67 秒。
- Media Foundation decoder transform 报告 `MF_SA_D3D_AWARE=1`。它没有提供 `MFT_ENUM_HARDWARE_URL_Attribute`，因此不能单凭这个 MFT 标记认定硬解；另用 Windows `GPU Engine(*)\Utilization Percentage` 对探针进程采样，`engtype_VideoDecode` 引擎在连续 10 个样本中约为 5.71–6.64%，确认这台 Intel UHD 机器确实在使用硬件视频解码。
- 人脸无界面回归：x86/x64 均通过群像 2 框、风景 0 框、卡通 0 框三项既有样例。

## 验收边界

无界面验证覆盖硬件解码引擎、GPU 视频处理、DXGI 表面输出、GDI/DC 互操作、完整视频帧流和人脸回归。尚未在可见窗口逐一检查五种布局中的视频/照片叠放、F 键切换、D 键文字叠层及不同 DPI/显卡行为；这些项目需你运行正式 EXE 做最后目视确认。GPU 硬解仅在系统 GPU、驱动和视频编码格式支持时可用，其他情况会回退软件路径。

## 构建和复测

```powershell
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all
powershell -ExecutionPolicy Bypass -File tools\build_gpu_probe.ps1 -Arch all
build\x64\gpu_mf_probe.exe tests\flower.mp4
powershell -ExecutionPolicy Bypass -File tools\measure_modules.ps1 -Arch all
```
