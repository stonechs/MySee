# 已知问题与缺陷记录

## 2026-11-23：Crinkler x86 TLS 崩溃已规避

- 根因：Crinkler 输出没有 PE TLS Directory；MSVC 版 stb_image 默认使用 `__declspec(thread)` 配置状态，触发 TLS 访问后崩溃。MySee 当前不调用 stb_image 的线程局部配置 setter。
- 修复：Crinkler 构建增加 `/DSTBI_NO_THREAD_LOCALS`，用进程级配置状态；静态 CRT 自定义入口版本已通过 `L` 键选目录及右键菜单冒烟。
- 实测：Crinkler 最终 EXE 27,543 B；导入清单含系统 `msvcrt.dll` 基础函数，无 UCRT API Set/VCRUNTIME 导入。空目录取消、目录选择和菜单交互通过；8 秒样例目录存活检查仅证明未崩溃，不代表播放画质或流畅度已验收。
- 旧实验记录：下面“Crinkler x86 实验版绕过 CRT 后在目录切换时崩溃”描述的是修复前输出，现已由本节结论取代。

## 历史失败记录（修复前）：Crinkler x86 绕过 CRT 后在目录切换时崩溃

- 复现：在有图片的目录启动 Crinkler 版，按 `L` 打开旧式文件夹选择框并确认目录；后台冒烟中进程退出码为 `-1073741819`（`0xC0000005`）。仅启动和创建窗口不能证明交互可用。
- 尝试：直接调用 `wWinMain` 的轻量入口可以生成约 27,650 B EXE，但确认目录后触发访问冲突。改用 MSVC 完整静态 CRT 启动时，Crinkler 因 Code part 大于 64 KiB 拒绝链接；动态 CRT 路径还遇到 Crinkler 无法解析的 UCRT API Set DLL 导入。
- 当时状态：Crinkler 尚未接入常规构建，失败测试件约 27,650 B。此产物已由阶段28修复后构建覆盖；最新可验证状态见上方“Crinkler x86 TLS 崩溃已规避”及阶段28报告。
- 相关命令：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\build_crinkler.ps1 -OutputRoot build\analysis\crinkler-retry`；启动/目录选择回归参见 `tools\test_folder_picker_smoke.ps1`。

### 后续对照：MSVC 常规链接器自定义入口

- `/MD` 动态 CRT、MSVC `link.exe`、`/ENTRY:CrinklerEntry`：生成 58,368 B EXE；空目录启动及 `L` 键选择目录、右键菜单冒烟均通过。导入表包含 `VCRUNTIME140.dll` 和 `api-ms-win-crt-*.dll`。
- `/MT` 静态 CRT、同一自定义入口：生成 183,296 B EXE，但启动即以 `0xC0000005` 退出。
- 结论：常规链接器配合 `/MD` 时，绕过 `wWinMainCRTStartup` 的当前入口能通过这些后台交互测试；这不能直接外推到 Crinkler。Crinkler 对动态 CRT API Set 导入的解析失败仍是单独限制。`/MD` 链接还报告 `.CRT` 节警告，完整运行时生命周期仍需更完整回归。

## 2026-11-23：MinGW GCC 对象不能直接用 Crinkler 完成当前 x86 链接

- 尝试：用项目的 i686 MinGW GCC 16.2.0 将五个应用源文件分别编译为 COFF 对象，再向 Crinkler 传入 MinGW 启动对象、UCRT/winpthreads 静态库及 Windows 导入库。
- 结果：Crinkler 报告缺少 UCRT/MinGW 运行库符号（如 `__imp____acrt_iob_func`、`_memset`、`_calloc`），加入 `libucrtbase.a` 后仍无法完成链接；该失败路径还触发 Crinkler 3.0b 崩溃并生成转储文件，转储已删除。
- 结论：MinGW 对象组合未能链接。MSVC 对象可由 Crinkler 链接，但现有最小入口仍有运行时崩溃，不能据此认为 Crinkler 构建已可用。
- 验证：完整 GCC x86/x64 版本构建通过；实验 Crinkler 链接和启动初步通过，但目录确认交互回归失败。参数与体积见[阶段28报告](../reports/阶段28-Crinkler-x86构建.md)。

## 2026-11-22：启动目录无图片时文件夹选择框未正常显示

- 用户反馈：启动目录没有图片时，未看到文件夹选择框。
- 根因：播放器主线程为 Media Foundation 初始化为 MTA；Windows 文档说明，MTA 调用 `SHBrowseForFolder` 时若设置 `BIF_NEWDIALOGSTYLE`/`BIF_USENEWUI` 会失败。阶段26用专用 STA 线程规避；按用户要求，阶段27改为旧式默认文件夹树并去掉这些标志，不创建对话框专用线程。
- 验证：x86/x64 EXE 在空工作目录启动均创建文件夹对话框；自动关闭后进程正常退出，见 `tools\test_folder_picker_smoke.ps1`。
- 当前限制：后台窗口探针证明对话框窗口已创建并可关闭；用户实际桌面上的可见性和选择目录后的完整播放流程仍待交互验收。
- 复测：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\test_folder_picker_smoke.ps1 -BuildRoot build\V1.2.3`。

## 2026-11-20：相机高分辨率 JPEG 不显示，布局切换时界面阻塞

- 复现目录：`test/`，含 12 张 2015 年相机 JPEG，分辨率约 3427×5140 至 5616×3744（约 17.6–21.0MP）。
- 根因：旧版 `image_load` 在 JPEG 解码后拒绝超过 16MP 的图片；这 12 张中 11 张超过上限，只有 `IMG_9525.jpg` 可显示。其余图片仍先消耗 CPU 完成解码，然后在前台 UI 线程失败返回；切换布局会重复尝试并短暂阻塞消息处理。
- 修复：输入上限提高到 64MP；成功解码后按比例缩小到最长边 2560 像素再转换为 BGRA；单个后台工作线程执行文件解码与 LBP 检测，UI 线程只接收并替换当前照片缓存，快速切换请求合并。
- 验证：x86、x64 无界面批量探针各自解码 12/12，且 12/12 返回一个合并保护框；可同时保留五张缓存。完整 12 张加载时间实测 x86 4540ms、x64 5323ms；因为加载转到工作线程，该时间不占用窗口消息线程。
- 仍未确认：没有进行前台桌面手动键盘验收；2560 像素缓存缩图在 4K 显示器上的细节呈现需要视觉检查。

## 2026-11-20：人脸保护框贴近显示格边缘

- 用户反馈：保护框虽被保留，但裁剪后过于接近显示格边缘。
- 修复：按裁剪图到显示格的缩放比例，把至少 16 个显示像素换算为源图裁剪余量。评分先最大化完整保护框数量与覆盖比例，再尽量保留周边边界，最后才考虑居中；靠近原图边缘或目标格比例不允许时优先完整保留保护框。`D` 叠层同时显示 `margin=16`。
- 验证：本阶段 x86/x64 合成场景与 `test/` 实际照片的留边回归结果记录于阶段16报告。
- 后续校准（V1.1.3）：16 像素按最终显示格的可见像素计算，再按缩放比例换算成源图余量；过宽保护框放不进窄格时将其居中到最大可见区域。测试记录见阶段17报告。

## 2026-11-20：人脸框在运行画面上偏到物体

- 复现图：`PNG_0d03750771398985911a0dbd885a1c99.jpg`，1080×1920；用户提供的 x64 EXE 与 V1.1.4 x64 构建哈希一致。
- 根因：LBP 检测框 `(466,430)-(818,782)` 与保护裁剪 `(0,303)-(1079,910)` 均正确；绘制时将裁剪矩形的纵坐标直接传给 `StretchDIBits`，实际显示取到图像下方区域，导致叠加框落在盒子上。
- 修复：绘制调用使用 `source_y = image_height - crop.bottom` 转换纵向源坐标；原始完整 BGRA 缓冲区仍直接传给 GDI，由一次 `StretchDIBits` 调用完成裁剪和缩放。
- 验证：用户确认新构建的目标图画面正常；x86/x64 构建成功，布局回归和人脸裁剪留边回归通过。构建体积、哈希与验证命令见阶段19报告。
- 说明（V1.1.6）：`sh - crop.bottom` 是对当前 Windows `StretchDIBits` 部分源矩形行为的兼容换算，不代表 top-down DIB 文档中的通用坐标原点。彩色行探针和跨架构结果见阶段20报告；更换绘制路径或调整坐标时需要重跑该探针。
