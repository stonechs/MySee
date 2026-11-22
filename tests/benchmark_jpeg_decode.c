/* 文件说明：比较 stb_image 与 Windows Imaging Component 的 JPEG 解码速度。 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <objbase.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#define STBI_NO_SIMD
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define MAX_FILES 256
#define REPEATS 5
typedef struct { wchar_t path[MAX_PATH]; BYTE *data; DWORD size; int w,h; } File;
static File files[MAX_FILES]; static int file_count;
static LARGE_INTEGER qpf;
static double stb_times[MAX_FILES*REPEATS], wic_times[MAX_FILES*REPEATS];
static IWICImagingFactory *factory;
/* 中文说明：预先读取 JPEG 文件，以便计时阶段排除磁盘 I/O。 */
static int load_bytes(File *f) {
    HANDLE h=CreateFileW(f->path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    LARGE_INTEGER z; DWORD got;
    if(h==INVALID_HANDLE_VALUE) return 0;
    if(!GetFileSizeEx(h,&z)||z.QuadPart<=0||z.QuadPart>64*1024*1024){CloseHandle(h);return 0;}
    f->data=(BYTE*)malloc((size_t)z.QuadPart); if(!f->data){CloseHandle(h);return 0;}
    f->size=(DWORD)z.QuadPart;
    if(!ReadFile(h,f->data,f->size,&got,NULL)||got!=f->size){free(f->data);f->data=NULL;CloseHandle(h);return 0;}
    CloseHandle(h); return 1;
}
/* 中文说明：枚举指定目录中的 JPEG，并载入压缩数据。 */
static int enumerate(const wchar_t *dir) {
    wchar_t pattern[MAX_PATH]; WIN32_FIND_DATAW fd; HANDLE h;
    _snwprintf(pattern,MAX_PATH,L"%s\\*",dir); pattern[MAX_PATH-1]=0;
    h=FindFirstFileW(pattern,&fd); if(h==INVALID_HANDLE_VALUE)return 0;
    do { size_t n=wcslen(fd.cFileName); if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        if(n<4||(_wcsicmp(fd.cFileName+n-4,L".jpg")&&!(n>=5&&!_wcsicmp(fd.cFileName+n-5,L".jpeg"))))continue;
        if(file_count>=MAX_FILES)break;
        _snwprintf(files[file_count].path,MAX_PATH,L"%s\\%s",dir,fd.cFileName);files[file_count].path[MAX_PATH-1]=0;
        if(load_bytes(&files[file_count]))file_count++;
    } while(FindNextFileW(h,&fd)); FindClose(h); return file_count;
}
/* 中文说明：按当前实现先读尺寸信息，再用 stb_image 解码成 RGB24。 */
static int decode_stb(File *f) {
    int w,h,c; unsigned char *rgb;
    if(!stbi_info_from_memory(f->data,(int)f->size,&w,&h,&c)||w<=0||h<=0||(uint64_t)w*h>64000000ULL)return 0;
    rgb=stbi_load_from_memory(f->data,(int)f->size,&w,&h,&c,3); if(!rgb)return 0;
    f->w=w;f->h=h;stbi_image_free(rgb);return 1;
}
/* 中文说明：使用 WIC 内存流、解码器和格式转换器输出 RGB24。 */
static int decode_wic(File *f) {
    IWICStream *stream=NULL; IWICBitmapDecoder *decoder=NULL; IWICBitmapFrameDecode *frame=NULL;
    IWICFormatConverter *conv=NULL; HRESULT hr; UINT w=0,h=0; size_t bytes; BYTE *rgb=NULL; int ok=0;
    hr=IWICImagingFactory_CreateStream(factory,&stream); if(FAILED(hr))goto done;
    hr=IWICStream_InitializeFromMemory(stream,f->data,f->size); if(FAILED(hr))goto done;
    hr=IWICImagingFactory_CreateDecoderFromStream(factory,(IStream*)stream,NULL,WICDecodeMetadataCacheOnLoad,&decoder); if(FAILED(hr))goto done;
    hr=IWICBitmapDecoder_GetFrame(decoder,0,&frame); if(FAILED(hr))goto done;
    hr=IWICBitmapFrameDecode_GetSize(frame,&w,&h); if(FAILED(hr)||!w||!h||(uint64_t)w*h>64000000ULL)goto done;
    hr=IWICImagingFactory_CreateFormatConverter(factory,&conv); if(FAILED(hr))goto done;
    hr=IWICFormatConverter_Initialize(conv,(IWICBitmapSource*)frame,&GUID_WICPixelFormat24bppRGB,WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom); if(FAILED(hr))goto done;
    bytes=(size_t)w*h*3; if(bytes/3!=(size_t)w*h)goto done; rgb=(BYTE*)malloc(bytes); if(!rgb)goto done;
    hr=IWICBitmapSource_CopyPixels((IWICBitmapSource*)conv,NULL,w*3,(UINT)bytes,rgb); if(FAILED(hr))goto done;
    f->w=(int)w;f->h=(int)h;ok=1;
 done:
    free(rgb); if(conv)IWICFormatConverter_Release(conv); if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder); if(stream)IWICStream_Release(stream); return ok;
}
/* 中文说明：读取高精度计数器并换算成微秒。 */
static double now_us(void){LARGE_INTEGER q;QueryPerformanceCounter(&q);return (double)q.QuadPart*1000000.0/(double)qpf.QuadPart;}
/* 中文说明：计算解码耗时的均值、中位数、P95 和最小值。 */
static void stats(const char *name,double *v,int n){int i,j;double sum=0,tmp;for(i=0;i<n;i++){sum+=v[i];for(j=i;j>0&&v[j]<v[j-1];j--){tmp=v[j];v[j]=v[j-1];v[j-1]=tmp;}}printf("%s mean=%.2f us median=%.2f us p95=%.2f us min=%.2f us\n",name,sum/n,v[n/2],v[(n-1)*95/100],v[0]);}
/* 中文说明：交替计时两个解码器，并汇总成功率、像素吞吐和耗时分布。 */
int wmain(int argc,wchar_t **argv){HRESULT com;int i,r,idx=0,fail_stb=0,fail_wic=0,dim_mismatch=0;uint64_t compressed_bytes=0,total_pixels=0;double a,b,sum_stb=0,sum_wic=0; if(argc<2){fwprintf(stderr,L"usage: decode_bench <folder>\n");return 2;}
    QueryPerformanceFrequency(&qpf);com=CoInitializeEx(NULL,COINIT_MULTITHREADED);if(FAILED(com)&&com!=RPC_E_CHANGED_MODE){printf("CoInitializeEx failed 0x%08lx\n",(unsigned long)com);return 3;}
    if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&factory))){printf("WIC factory creation failed\n");return 4;}
    if(!enumerate(argv[1])){fwprintf(stderr,L"no JPEG files\n");return 5;}
    for(i=0;i<file_count;i++)compressed_bytes+=files[i].size;
    printf("files=%d compressed_total=%llu bytes repeats=%d warmup=1 input_preloaded=yes output=RGB24 face_detection=no\n",file_count,(unsigned long long)compressed_bytes,REPEATS);
    for(i=0;i<file_count;i++){int sw=0,sh=0;if(!decode_stb(&files[i]))fail_stb++;sw=files[i].w;sh=files[i].h;if(!decode_wic(&files[i]))fail_wic++;if(sw!=files[i].w||sh!=files[i].h)dim_mismatch++;total_pixels+=(uint64_t)files[i].w*files[i].h;}
    printf("decoded_pixels_total=%.2f MP avg=%.3f MP/image dimension_mismatches=%d\n",(double)total_pixels/1000000.0,(double)total_pixels/file_count/1000000.0,dim_mismatch);
    for(r=0;r<REPEATS;r++)for(i=0;i<file_count;i++){
        double t; if(((r+i)&1)==0){t=now_us();if(!decode_stb(&files[i]))fail_stb++;stb_times[idx]=now_us()-t;t=now_us();if(!decode_wic(&files[i]))fail_wic++;wic_times[idx]=now_us()-t;}
        else {t=now_us();if(!decode_wic(&files[i]))fail_wic++;wic_times[idx]=now_us()-t;t=now_us();if(!decode_stb(&files[i]))fail_stb++;stb_times[idx]=now_us()-t;}
        idx++;
    }
    for(i=0;i<idx;i++){sum_stb+=stb_times[i];sum_wic+=wic_times[i];}
    stats("stb_image",stb_times,idx);stats("WIC",wic_times,idx);
    printf("throughput mean: stb=%.2f MP/s WIC=%.2f MP/s\n",(double)total_pixels*REPEATS/sum_stb,(double)total_pixels*REPEATS/sum_wic);
    printf("decode_failures: stb=%d wic=%d; dimension mismatches=%d\n",fail_stb,fail_wic,dim_mismatch);
    for(i=0;i<file_count;i++)free(files[i].data);IWICImagingFactory_Release(factory);if(SUCCEEDED(com))CoUninitialize();if(fail_stb||fail_wic)return 6;if(dim_mismatch)return 7;return 0;
}
