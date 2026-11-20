# MySee 项目状态

更新日期：2026-11-20
当前版本：V1.1.3
最新阶段：17，显示像素留边校准
阶段15实现提交：`131f165`
阶段16实现提交：`12380de`
阶段17实现提交：`bce85ba`

## 当前状态

- 支持 Windows x86/x64、七种图片布局、JPEG 人脸保护裁剪、Media Foundation H.264 MP4 全屏及图片混排播放。
- JPEG 输入上限为 64MP；解码后按比例缩到最长边 2560 像素，降低五图缓存占用。
- 图片解码与人脸检测由单个后台工作线程完成，结果通过窗口消息在 UI 线程安全替换；加载期间键盘消息不被同步解码阻塞，快速切换会合并到最新布局。
- `test/` 中 12 张相机照片此前只有 1 张小于 16MP 上限；本阶段调整后 x86/x64 均成功解码 12/12，12/12 检出人脸保护框。
- 照片裁剪会尽量在合并保护框四周保留至少 16 个显示像素，并按图像缩放比例换算；无法满足留边时优先保证保护框完整显示。

## 构建与验证

- 构建：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\build.ps1 -Arch all -OutputRoot build\V1.1.3`
- 图片批量无界面测试：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_image_folder.ps1 -Arch all -Folder test`
- 人脸留边测试：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_face_crop_margin.ps1 -Arch all`
- 布局回归：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_layouts.ps1 -Arch all`
- 本阶段 EXE 字节数及测试结果见 [阶段17报告](../reports/阶段17-显示像素留边校准.md)；高像素照片支持见 [阶段15报告](../reports/阶段15-高像素照片与后台加载.md)。

## 遗留事项

- 尚未在桌面前台逐项手动验证本阶段按键响应；本阶段使用后台无界面照片/缓存/布局测试，并通过 x86/x64 实际构建检查异步加载代码。
- 2560 像素的缓存缩图足以覆盖常见显示器，但高分辨率屏幕上的原图细节显示效果仍待用户检查。
