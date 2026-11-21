# MySee 项目状态

更新日期：2026-11-21
当前版本：V1.2.0
最新阶段：24，Q键随机选图
阶段15实现提交：`131f165`
阶段16实现提交：`12380de`
阶段17实现提交：`bce85ba`
阶段18实现提交：`0c6cfca`
阶段19实现提交：`fd9c772`
阶段20实现提交：`cf050a0`
阶段21实现提交：`661f118`
阶段22实现提交：`2ffa502`
阶段23实现提交：`9b8300e`
阶段24实现提交：`c263224`

## 当前状态

- 2026-11-21 V1.2.0：按 Q 在顺序和随机选图间切换。随机模式采用整轮洗牌，遍历完当前轮次后再重新洗牌；切换时若照片正在后台加载，会使旧请求失效并按新模式重新请求。x86/x64 无界面回归和构建通过，窗口按键实测未做。详见[阶段24报告](../reports/阶段24-Q键随机选图.md)。

- 2026-11-20 V1.1.6：在 `draw_bitmap` 旁记录 top-down DIB 非零源 Y 的 Windows 兼容行为与 `sh - crop.bottom` 换算原因；新增独立 GDI 彩色行序探针。程序绘制代码无行为变化；x86/x64 重编译结果分别与 V1.1.5 二进制哈希一致。布局、人脸留边、12 张 JPEG 解码/人脸保护、GDI 源矩形行序探针均通过，详见 [阶段20报告](../reports/阶段20-GDI坐标兼容说明与回归.md)。
- 2026-11-21 V1.1.9：视频在目标格铺满后若保留不足 60% 的源画面就跳过，继续尝试其他视频；无适合视频时补齐照片。比例边界、布局与幻灯片控制回归、Media Foundation 读取视频尺寸和解码测试均通过；窗口混排场景未做视觉验收。详见[阶段23报告](../reports/阶段23-视频过度裁剪跳过.md)。
- 2026-11-21 V1.1.8：回退 V1.1.7 的人脸参数，恢复 V1.1.6 的原级联阈值和 2 票门槛。双架构 EXE 与 V1.1.6 的 SHA-256 完全相同；12 张照片、七种布局、裁剪留边的无界面回归通过。详见[阶段22报告](../reports/阶段22-LBP参数回退.md)。
- 2026-11-21 V1.1.8：回退 V1.1.7 的人脸参数，恢复 V1.1.6 的原级联阈值和 2 票门槛。双架构 EXE 与 V1.1.6 的 SHA-256 完全相同；12 张照片、七种布局、裁剪留边的无界面回归通过。详见[阶段22报告](../reports/阶段22-LBP参数回退.md)。
- 2026-11-21 V1.1.7（历史版本，已由 V1.1.8 回退）：每级阈值 -0.05、1 票、合并最大 3 框。用户实际显示中观察到保护框过大、裁剪后人脸被挤出；参数比较和 DNN 对比图见[阶段21报告](../reports/阶段21-LBP人脸保护召回改善.md)。
- 2026-11-20 GDI 裁剪坐标复核：检测框和人脸裁剪算法给出的矩形正确；问题在将裁剪矩形传给 `StretchDIBits` 时的纵向源坐标。现以 `source_y = image_height - crop.bottom` 转换，用户确认新构建在目标图上显示正常。x86/x64 构建及布局、人脸裁剪回归通过；日志和验证细节见 [阶段19报告](../reports/阶段19-GDI裁剪坐标修正.md)。
- 支持 Windows x86/x64、七种图片布局、JPEG 人脸保护裁剪、Media Foundation H.264 MP4 全屏及图片混排播放。
- JPEG 输入上限为 64MP；解码后按比例缩到最长边 2560 像素，降低五图缓存占用。
- 图片解码与人脸检测由单个后台工作线程完成，结果通过窗口消息在 UI 线程安全替换；切换布局时维持当前布局，直到新照片准备好再提交切换，快速按下一页会合并到最新目标。
- 视频混排时旧照片保留且当前视频继续播放；若视频在照片就绪前结束或到达 30 秒上限，会停止音频并保留最后一帧，待照片加载后切页。
- 切换加载期间新旧照片缓存会短暂共存；两个五图缓存组在全部为 2560×2560 图时估算最多约 250 MiB 像素缓冲，尚未实测峰值。
- `test/` 中 12 张相机照片此前只有 1 张小于 16MP 上限；本阶段调整后 x86/x64 均成功解码 12/12，12/12 检出人脸保护框。
- 照片裁剪会尽量在合并保护框四周保留至少 16 个显示像素，并按图像缩放比例换算；无法满足留边时优先保证保护框完整显示。

## 构建与验证

- 构建：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all -OutputRoot build\V1.2.0`
- 随机选图顺序回归：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_photo_order.ps1 -Arch all`
- 视频裁剪阈值回归：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_video_crop.ps1 -Arch all -OutputRoot build\V1.2.0\tests\video_crop`
- 图片批量无界面测试：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_image_folder.ps1 -Arch all -Folder test`
- 人脸留边测试：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_face_crop_margin.ps1 -Arch all`
- 布局回归：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_layouts.ps1 -Arch all`
- 本阶段 EXE 字节数及测试结果见[阶段23报告](../reports/阶段23-视频过度裁剪跳过.md)；LBP 参数回退见[阶段22报告](../reports/阶段22-LBP参数回退.md)，GDI 行序验证见 [阶段20报告](../reports/阶段20-GDI坐标兼容说明与回归.md)，照片切换保留画面见 [阶段18报告](../reports/阶段18-无黑屏切换与视频保持.md)，前阶段人脸留边与高像素照片支持见 [阶段17报告](../reports/阶段17-显示像素留边校准.md) 和 [阶段15报告](../reports/阶段15-高像素照片与后台加载.md)。

## 遗留事项

- 按既定方式仅做后台无界面验证；本阶段尚未观察窗口中的视觉切换，也未运行带视频的端到端播放场景。
- 2560 像素的缓存缩图足以覆盖常见显示器，但高分辨率屏幕上的原图细节显示效果仍待用户检查。
