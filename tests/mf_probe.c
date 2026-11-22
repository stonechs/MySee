/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <stdio.h>
#include <wchar.h>

/* 中文说明：打开指定视频并打印 Media Foundation 流信息和解码样本。 */
int wmain(int argc, wchar_t **argv) {
    IMFSourceReader *reader = NULL;
    IMFAttributes *attrs = NULL;
    IMFMediaType *type = NULL;
    IMFSample *sample = NULL;
    IMFMediaBuffer *buffer = NULL;
    HRESULT hr;
    DWORD flags = 0, stream = 0;
    LONGLONG timestamp = 0;
    UINT32 width = 0, height = 0;
    BYTE *data = NULL;
    DWORD max_len = 0, current_len = 0;
    LONG stride = 0;
    UINT64 frame_count = 0;
    LONGLONG first_timestamp = 0, last_timestamp = 0;
    int result = 1;
    int mf_started = 0;

    if (argc != 2) { fwprintf(stderr, L"usage: mf_probe video.mp4\n"); return 2; }
    hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(hr)) goto done;
    hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
    if (FAILED(hr)) goto com_done;
    mf_started = 1;
    hr = MFCreateAttributes(&attrs, 1);
    if (FAILED(hr)) goto mf_done;
    hr = IMFAttributes_SetUINT32(attrs, &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    if (FAILED(hr)) goto mf_done;
    hr = MFCreateSourceReaderFromURL(argv[1], attrs, &reader);
    if (FAILED(hr)) goto mf_done;
    IMFSourceReader_SetStreamSelection(reader, MF_SOURCE_READER_ALL_STREAMS, FALSE);
    hr = IMFSourceReader_SetStreamSelection(reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);
    if (FAILED(hr)) goto mf_done;
    hr = MFCreateMediaType(&type);
    if (FAILED(hr)) goto mf_done;
    hr = IMFMediaType_SetGUID(type, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
    if (FAILED(hr)) goto mf_done;
    hr = IMFMediaType_SetGUID(type, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32);
    if (FAILED(hr)) goto mf_done;
    hr = IMFSourceReader_SetCurrentMediaType(reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, type);
    if (FAILED(hr)) goto mf_done;
    hr = IMFSourceReader_ReadSample(reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &stream, &flags, &timestamp, &sample);
    if (FAILED(hr) || (flags & MF_SOURCE_READERF_ENDOFSTREAM) || !sample) goto mf_done;
    hr = IMFSourceReader_GetCurrentMediaType(reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &type);
    if (FAILED(hr)) goto mf_done;
    /* MF_MT_FRAME_SIZE packs width and height into one UINT64. */
    {
        UINT64 frame_size = 0;
        hr = IMFMediaType_GetUINT64(type, &MF_MT_FRAME_SIZE, &frame_size);
        if (FAILED(hr)) goto mf_done;
        width = (UINT32)(frame_size >> 32);
        height = (UINT32)frame_size;
    }
    IMFMediaType_GetUINT32(type, &MF_MT_DEFAULT_STRIDE, (UINT32 *)&stride);
    hr = IMFSample_ConvertToContiguousBuffer(sample, &buffer);
    if (FAILED(hr)) goto mf_done;
    hr = IMFMediaBuffer_Lock(buffer, &data, &max_len, &current_len);
    if (FAILED(hr)) goto mf_done;
    first_timestamp = last_timestamp = timestamp;
    frame_count = 1;
    wprintf(L"first_frame=%ux%u stride=%ld sample_bytes=%lu timestamp_100ns=%lld flags=0x%08lx\n",
            width, height, stride, (unsigned long)current_len, timestamp, (unsigned long)flags);
    IMFMediaBuffer_Unlock(buffer);
    IMFMediaBuffer_Release(buffer); buffer = NULL;
    IMFSample_Release(sample); sample = NULL;
    for (;;) {
        hr = IMFSourceReader_ReadSample(reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0,
                                        &stream, &flags, &timestamp, &sample);
        if (FAILED(hr)) goto mf_done;
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (!sample) continue;
        if (timestamp < last_timestamp) { hr = E_UNEXPECTED; goto mf_done; }
        last_timestamp = timestamp;
        frame_count++;
        IMFSample_Release(sample); sample = NULL;
    }
    wprintf(L"decoded_frames=%llu duration_100ns=%lld eof=yes timestamps=monotonic\n",
            (unsigned long long)frame_count, last_timestamp - first_timestamp);
    result = 0;
mf_done:
    if (attrs) IMFAttributes_Release(attrs);
    if (buffer) IMFMediaBuffer_Release(buffer);
    if (sample) IMFSample_Release(sample);
    if (type) IMFMediaType_Release(type);
    if (reader) IMFSourceReader_Release(reader);
    if (mf_started) MFShutdown();
com_done:
    CoUninitialize();
done:
    if (result) fwprintf(stderr, L"Media Foundation probe failed: HRESULT=0x%08lx\n", (unsigned long)hr);
    return result;
}
