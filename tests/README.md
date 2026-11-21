# 本地验证样例

- `sample-set/sample1.jpg` 至 `sample4.jpg`：本地生成的彩色 640×480 JPEG，用于解码与轮播启动检查。
- `sample-set/flower.mp4`：MDN CC0 H.264 MP4 样例副本，用于混排轮播启动；原件也保留为 `flower.mp4`，供 Source Reader 探针直接使用。
- `image_probe.c`：解码 JPEG 并运行人脸裁剪检测的探针。
- `mf_probe.c`：完整读取 MP4 的 RGB32 视频流直到 EOF，报告首帧尺寸/stride/数据长度及帧数，并检查时间戳单调性。
- `gpu_mf_probe.c`：配置 D3D11 Device Manager 和 DXVA，验证 Source Reader 输出 DXGI NV12 表面，并调用 D3D11 Video Processor 完成 GPU 缩放与呈现后读到 EOF。
- `image_stub.c`：用于模块尺寸归因的空图片实现，不进入正式程序。
- `test_layouts.c` / `tools/test_layouts.ps1`：无界面验证七种布局的单元格边界，并检查三竖条和五竖条在多种窗口宽度下连续无缝。
- `test_image_folder.c` / `tools/test_image_folder.ps1`：无界面逐张解码指定文件夹中的 JPEG，验证全部照片可识别并同时保留最多五张缓存；默认测试 `test/`。
- `test_face_crop_margin.c` / `tools/test_face_crop_margin.ps1`：无界面验证 16 个显示像素保护边界、横竖画幅、人脸完整性及原图边缘无法满足留边时的回退行为。
- `test_stretchdibits_y.c` / `tools/test_stretchdibits_y.ps1`：无窗口验证 `StretchDIBits` 对正/负 `biHeight` 的整图行序和 top-down DIB 非零源 Y 裁剪行为；脚本可用 `-Arch x86|x64|all` 构建运行。该探针锁定当前 Windows 兼容路径的实测结果。

真人脸检测样例取自 `ageitgey/face_recognition` 仓库的 `examples/obama.jpg`，仅临时放在忽略目录 `work/`，未随项目分发。该单张样例检出一张人脸；测试不能代表不同姿态、光线和肤色下的检出率。
