/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <stdio.h>
#include "../src/audio.c"
/* 中文说明：通过音频输入路径验证解码、缓冲和播放流程。 */
int main(int argc, char **argv) {
    wchar_t path[MAX_PATH];
    int n, i;
    if (argc != 2) return 2;
    n = mbstowcs(path, argv[1], MAX_PATH - 1);
    if (n < 0) return 2;
    path[n] = 0;
    if (volume_percent != 0) return 3;
    audio_adjust_volume(10);
    if (volume_percent != 10) return 4;
    audio_adjust_volume(-10);
    if (volume_percent != 0) return 5;
    audio_adjust_volume(120);
    if (volume_percent != 100) return 7;
    audio_adjust_volume(-120);
    if (volume_percent != 0) return 8;
    {
        int16_t pcm[2] = {10000, -10000};
        scale_pcm((BYTE *)pcm, sizeof(pcm), 0);
        if (pcm[0] || pcm[1]) return 9;
        pcm[0] = 10000; pcm[1] = -10000;
        scale_pcm((BYTE *)pcm, sizeof(pcm), 25);
        if (pcm[0] != 2500 || pcm[1] != -2500) return 10;
    }
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) return 6;
    audio_start(path);
    for (i = 0; i < 500; ++i) {
        LONG state = InterlockedCompareExchange(&audio_worker_state, 0, 0);
        if (InterlockedCompareExchange(&audio_submit_count, 0, 0) >= 4) break;
        if (state < 0) break;
        Sleep(10);
    }
    printf("muted_default=yes audio_worker_state=%ld queued_blocks=%ld refill_verified=%s\n",
           InterlockedCompareExchange(&audio_worker_state, 0, 0),
           InterlockedCompareExchange(&audio_submit_count, 0, 0),
           InterlockedCompareExchange(&audio_submit_count, 0, 0) >= 4 ? "yes" : "no");
    audio_stop();
    MFShutdown();
    return InterlockedCompareExchange(&audio_submit_count, 0, 0) >= 4 ? 0 : 1;
}
