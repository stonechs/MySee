#ifndef MYSEE_AUDIO_H
#define MYSEE_AUDIO_H
#include <windows.h>
void audio_start(const wchar_t *path);
void audio_stop(void);
void audio_adjust_volume(int delta);
#endif
