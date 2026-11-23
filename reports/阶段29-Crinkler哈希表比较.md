# 阶段29：Crinkler 哈希表大小比较

日期：2026-11-23
基于：V1.2.4 阶段28构建

## 实测结果

| 哈希表 | Crinkler x86 EXE | 相对 32 MB |
|---:|---:|---:|
| 32 MB | 27,543 B | 基准 |
| 1 MB | 34,240 B | 增加 6,697 B（约 24.3%） |

Crinkler 输出的真实压缩总段从 26,834 B 增至 33,531 B，日志中的 “Bytes lost to hashing” 从 669.58 B 升至 7,366.58 B。其余对象、编译参数、压缩模式和排序参数相同。

## 验证

- 1 MB 构建命令：`powershell -NoProfile -ExecutionPolicy Bypass -File tools\build_crinkler.ps1 -OutputRoot build\analysis\crinkler-hash1 -HashSize 1`。
- `tools\test_folder_picker_smoke.ps1 -BuildRoot build\analysis\crinkler-hash1 -UseCrinkler`：空目录启动取消、L 键目录选择、右键菜单均通过；x64 使用 V1.2.3 常规构建作对照。
- 候选版输出在 `build\analysis\crinkler-hash1\x86-crinkler\MySee.exe`，未覆盖 V1.2.3 目录中已提交的 32 MB 版本。

## 结论

1 MB 哈希表显著增加最终文件大小。本轮保留 32 MB 作为默认值；构建脚本新增 `-HashSize` 参数，便于后续对其他值做同条件实测。
