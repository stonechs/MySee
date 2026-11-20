#ifndef MYSEE_GPU_VIDEO_H
#define MYSEE_GPU_VIDEO_H
#include <windows.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mfobjects.h>

int gpu_video_init(HWND hwnd);
void gpu_video_shutdown(void);
int gpu_video_ready(void);
int gpu_video_open_reader(const wchar_t *path, IMFSourceReader **reader, int *width, int *height);
int gpu_video_reader_hardware_mft_marked(IMFSourceReader *reader);
int gpu_video_begin_frame(int clear_background);
int gpu_video_draw_sample(IMFSample *sample, int width, int height, RECT destination);
HRESULT gpu_video_last_error(void);
int gpu_video_error_step(void);
HDC gpu_video_get_dc(void);
void gpu_video_present(void);

#endif
