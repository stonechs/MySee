/* 文件说明：音频解码、音量控制与播放缓冲实现。 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mfobjects.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "audio.h"

static HANDLE audio_thread_handle, stop_event;
static volatile LONG volume_percent;
#ifdef MYSEE_AUDIO_TEST
static volatile LONG audio_worker_state;
static volatile LONG audio_submit_count;
#define AUDIO_STATE(v) InterlockedExchange(&audio_worker_state,(v))
#else
#define AUDIO_STATE(v) ((void)0)
#endif

/* 中文说明：按指定步进调整音量并限制有效范围。 */
void audio_adjust_volume(int delta)
{
    LONG old_value, new_value;
    do {
        old_value = InterlockedCompareExchange(&volume_percent, 0, 0);
        new_value = old_value + delta;
        if (new_value < 0) new_value = 0;
        if (new_value > 100) new_value = 100;
    } while (InterlockedCompareExchange(&volume_percent, new_value, old_value) != old_value);
}

/* 中文说明：按当前音量缩放解码后的 PCM 采样。 */
static void scale_pcm(BYTE *data, DWORD bytes, LONG percent)
{
    size_t i;
    int16_t *pcm;
    if (!percent) { ZeroMemory(data, bytes); return; }
    if (percent >= 100) return;
    pcm = (int16_t *)data;
    for (i = 0; i < bytes / sizeof(int16_t); ++i)
        pcm[i] = (int16_t)(((LONG)pcm[i] * percent) / 100);
}

typedef struct {
    IMFSample *sample;
    IMFMediaBuffer *buffer;
    BYTE *pending;
    DWORD maximum, current;
    size_t size, position;
    int eof;
} AudioInput;

/* 中文说明：将解码音频补齐或截短到音频设备所需长度。 */
static DWORD fill_pcm(IMFSourceReader *reader, AudioInput *input, BYTE *out, DWORD capacity)
{
    size_t written = 0;
    DWORD flags = 0;
    while (written < capacity && !input->eof) {
        size_t available, count;
        if (input->position >= input->size) {
            free(input->pending); input->pending = NULL;
            input->size = input->position = 0;
            if (input->buffer) { IMFMediaBuffer_Release(input->buffer); input->buffer = NULL; }
            if (input->sample) { IMFSample_Release(input->sample); input->sample = NULL; }
            if (FAILED(IMFSourceReader_ReadSample(reader, MF_SOURCE_READER_FIRST_AUDIO_STREAM,
                    0, NULL, &flags, NULL, &input->sample)) ||
                (flags & MF_SOURCE_READERF_ENDOFSTREAM)) { input->eof = 1; break; }
            if (!input->sample || FAILED(IMFSample_ConvertToContiguousBuffer(input->sample, &input->buffer)) ||
                !input->buffer) { input->eof = 1; break; }
            {
                BYTE *data = NULL;
                if (FAILED(IMFMediaBuffer_Lock(input->buffer, &data, &input->maximum, &input->current))) {
                    input->eof = 1; break;
                }
                input->pending = (BYTE *)malloc(input->current ? input->current : 1);
                if (input->pending && input->current) memcpy(input->pending, data, input->current);
                IMFMediaBuffer_Unlock(input->buffer);
                if (!input->pending || !input->current) { input->eof = 1; break; }
                input->size = input->current;
            }
        }
        available = input->size - input->position;
        count = capacity - written;
        if (count > available) count = available;
        memcpy(out + written, input->pending + input->position, count);
        written += count;
        input->position += count;
    }
    return (DWORD)written;
}

/* 中文说明：后台读取视频音频、解码并持续提交播放缓冲。 */
static DWORD WINAPI audio_worker(void *parameter)
{
    wchar_t *path = (wchar_t *)parameter;
    IMFSourceReader *reader = NULL;
    IMFMediaType *native_type = NULL, *output_type = NULL;
    AudioInput input;
    BYTE *audio_data[3] = { NULL, NULL, NULL };
    DWORD buffer_bytes;
    HRESULT hr;
    int com_initialized = 0, wave_open = 0;
    int prepared[3] = { 0, 0, 0 }, active[3] = { 0, 0, 0 }, i;
    UINT32 channels = 2, sample_rate = 48000, block_align;
    WAVEFORMATEX format;
    HWAVEOUT wave = NULL;
    WAVEHDR headers[3];
    HANDLE audio_event = NULL, waits[2];

    ZeroMemory(&input, sizeof(input));
    ZeroMemory(headers, sizeof(headers));
    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) goto done;
    com_initialized = 1;
    hr = MFCreateSourceReaderFromURL(path, NULL, &reader);
    if (FAILED(hr)) goto done;
    AUDIO_STATE(1);
    IMFSourceReader_SetStreamSelection(reader, MF_SOURCE_READER_ALL_STREAMS, FALSE);
    hr = IMFSourceReader_SetStreamSelection(reader, MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
    if (FAILED(hr)) goto done;
    hr = IMFSourceReader_GetNativeMediaType(reader, MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, &native_type);
    if (FAILED(hr) || !native_type) goto done;
    IMFMediaType_GetUINT32(native_type, &MF_MT_AUDIO_NUM_CHANNELS, &channels);
    IMFMediaType_GetUINT32(native_type, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &sample_rate);
    if (channels < 1 || channels > 8 || sample_rate < 8000 || sample_rate > 192000) goto done;

    block_align = channels * 2;
    hr = MFCreateMediaType(&output_type);
    if (SUCCEEDED(hr)) hr = IMFMediaType_SetGUID(output_type, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    if (SUCCEEDED(hr)) hr = IMFMediaType_SetGUID(output_type, &MF_MT_SUBTYPE, &MFAudioFormat_PCM);
    if (SUCCEEDED(hr)) hr = IMFMediaType_SetUINT32(output_type, &MF_MT_AUDIO_NUM_CHANNELS, channels);
    if (SUCCEEDED(hr)) hr = IMFMediaType_SetUINT32(output_type, &MF_MT_AUDIO_SAMPLES_PER_SECOND, sample_rate);
    if (SUCCEEDED(hr)) hr = IMFMediaType_SetUINT32(output_type, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    if (SUCCEEDED(hr)) hr = IMFMediaType_SetUINT32(output_type, &MF_MT_AUDIO_BLOCK_ALIGNMENT, block_align);
    if (SUCCEEDED(hr)) hr = IMFMediaType_SetUINT32(output_type, &MF_MT_AUDIO_AVG_BYTES_PER_SECOND, sample_rate * block_align);
    if (SUCCEEDED(hr)) hr = IMFSourceReader_SetCurrentMediaType(reader, MF_SOURCE_READER_FIRST_AUDIO_STREAM, NULL, output_type);
    if (FAILED(hr)) goto done;
    AUDIO_STATE(2);

    ZeroMemory(&format, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = (WORD)channels;
    format.nSamplesPerSec = sample_rate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = (WORD)block_align;
    format.nAvgBytesPerSec = sample_rate * block_align;
    buffer_bytes = format.nAvgBytesPerSec / 10;
    buffer_bytes -= buffer_bytes % block_align;
    for (i = 0; i < 3; ++i) {
        audio_data[i] = (BYTE *)malloc(buffer_bytes);
        if (!audio_data[i]) goto done;
    }
    audio_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!audio_event) goto done;
    if (waveOutOpen(&wave, WAVE_MAPPER, &format, (DWORD_PTR)audio_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) goto done;
    wave_open = 1;
    AUDIO_STATE(3);
    waits[0] = stop_event;
    waits[1] = audio_event;

    for (i = 0; i < 3; ++i) {
        DWORD bytes_written;
        headers[i].lpData = (LPSTR)audio_data[i];
        if (waveOutPrepareHeader(wave, &headers[i], sizeof(headers[i])) != MMSYSERR_NOERROR) goto done;
        prepared[i] = 1;
        bytes_written = fill_pcm(reader, &input, audio_data[i], buffer_bytes);
        if (!bytes_written) break;
        scale_pcm(audio_data[i], bytes_written,
            InterlockedCompareExchange(&volume_percent, 0, 0));
        headers[i].dwBufferLength = bytes_written;
        if (waveOutWrite(wave, &headers[i], sizeof(headers[i])) != MMSYSERR_NOERROR) goto done;
#ifdef MYSEE_AUDIO_TEST
        InterlockedIncrement(&audio_submit_count);
#endif
        active[i] = 1;
        AUDIO_STATE(4);
    }

    while (WaitForSingleObject(stop_event, 0) != WAIT_OBJECT_0) {
        int queued = 0, submitted = 0;
        for (i = 0; i < 3; ++i) {
            DWORD bytes_written;
            if (!active[i]) continue;
            queued = 1;
            if (!(headers[i].dwFlags & WHDR_DONE)) continue;
            active[i] = 0;
            if (input.eof) continue;
            bytes_written = fill_pcm(reader, &input, audio_data[i], buffer_bytes);
            if (!bytes_written) continue;
            scale_pcm(audio_data[i], bytes_written,
                InterlockedCompareExchange(&volume_percent, 0, 0));
            headers[i].dwBufferLength = bytes_written;
            headers[i].dwFlags &= ~WHDR_DONE;
            if (waveOutWrite(wave, &headers[i], sizeof(headers[i])) != MMSYSERR_NOERROR)
                goto done;
#ifdef MYSEE_AUDIO_TEST
            InterlockedIncrement(&audio_submit_count);
#endif
            active[i] = 1;
            submitted = 1;
        }
        if (!queued) break;
        if (!submitted && WaitForMultipleObjects(2, waits, FALSE, INFINITE) == WAIT_OBJECT_0)
            break;
    }

done:
#ifdef MYSEE_AUDIO_TEST
    if (InterlockedCompareExchange(&audio_worker_state, 0, 0) < 4) AUDIO_STATE(-1);
#endif
    if (wave_open) waveOutReset(wave);
    if (wave_open) for (i = 0; i < 3; ++i)
        if (prepared[i]) waveOutUnprepareHeader(wave, &headers[i], sizeof(headers[i]));
    if (wave) waveOutClose(wave);
    if (audio_event) CloseHandle(audio_event);
    for (i = 0; i < 3; ++i) free(audio_data[i]);
    free(input.pending);
    if (input.buffer) IMFMediaBuffer_Release(input.buffer);
    if (input.sample) IMFSample_Release(input.sample);
    if (output_type) IMFMediaType_Release(output_type);
    if (native_type) IMFMediaType_Release(native_type);
    if (reader) IMFSourceReader_Release(reader);
    if (com_initialized) CoUninitialize();
    return 0;
}

/* 中文说明：停止音频线程并释放同步对象和媒体资源。 */
void audio_stop(void)
{
    if (audio_thread_handle) {
        if (stop_event) SetEvent(stop_event);
        WaitForSingleObject(audio_thread_handle, INFINITE);
        CloseHandle(audio_thread_handle);
        audio_thread_handle = NULL;
    }
    if (stop_event) { CloseHandle(stop_event); stop_event = NULL; }
}

/* 中文说明：启动视频音频解码播放，初始音量保持静音。 */
void audio_start(const wchar_t *path)
{
    audio_stop();
    AUDIO_STATE(0);
#ifdef MYSEE_AUDIO_TEST
    InterlockedExchange(&audio_submit_count, 0);
#endif
    if (!path || !*path) return;
    stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!stop_event) return;
    audio_thread_handle = CreateThread(NULL, 0, audio_worker, (void *)path, 0, NULL);
    if (!audio_thread_handle) {
        CloseHandle(stop_event); stop_event = NULL;
    }
}
