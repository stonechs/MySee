/* 文件说明：为 Crinkler 版绕过通用 CRT 启动，转入应用的 Unicode WinMain。 */
#include <windows.h>

extern int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show);

/* 中文说明：跳过进程命令行中的 EXE 路径，返回与 wWinMain 参数一致的命令行尾部。 */
static PWSTR crinkler_command_line(void) {
    PWSTR p = GetCommandLineW();
    if (*p == L'"') {
        ++p;
        while (*p && *p != L'"') ++p;
        if (*p) ++p;
    } else {
        while (*p && *p != L' ' && *p != L'\t') ++p;
    }
    while (*p == L' ' || *p == L'\t') ++p;
    return p;
}

/* 中文说明：直接调用应用入口，并由 Windows 结束进程，避免依赖 CRT startup。 */
void CrinklerEntry(void) {
    int result = wWinMain(GetModuleHandleW(NULL), NULL, crinkler_command_line(), SW_SHOWDEFAULT);
    ExitProcess((UINT)result);
}
