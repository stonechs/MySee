#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#define STBI_NO_SIMD
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "viewer.h"
#include <stdlib.h>

int image_load(const wchar_t *path, Picture *out) {
    HANDLE f; LARGE_INTEGER n; DWORD got; unsigned char *src; int w,h,c; size_t i,pixels;
    f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE) return 0;
    if(!GetFileSizeEx(f,&n)||n.QuadPart<=0||n.QuadPart>64*1024*1024){CloseHandle(f);return 0;}
    src=(unsigned char*)malloc((size_t)n.QuadPart);
    if(!src){CloseHandle(f);return 0;}
    if(!ReadFile(f,src,(DWORD)n.QuadPart,&got,NULL)||got!=(DWORD)n.QuadPart){free(src);CloseHandle(f);return 0;}
    CloseHandle(f);
    {
        unsigned char *rgb=stbi_load_from_memory(src,(int)n.QuadPart,&w,&h,&c,3); free(src);
        if(!rgb||w<=0||h<=0||(uint64_t)w*h>16000000){if(rgb)stbi_image_free(rgb);return 0;}
        pixels=(size_t)w*h; out->bgra=(unsigned char*)malloc(pixels*4);
        if(!out->bgra){stbi_image_free(rgb);return 0;}
        for(i=0;i<pixels;i++){out->bgra[i*4]=rgb[i*3+2];out->bgra[i*4+1]=rgb[i*3+1];out->bgra[i*4+2]=rgb[i*3];out->bgra[i*4+3]=0;}
        stbi_image_free(rgb);
    }
    out->w=w;out->h=h;out->has_face=0;out->face_count=0;
    out->face_count=face_detect(out,&out->face,out->faces,MYSEE_MAX_FACES);out->has_face=out->face_count>0;
    if(!out->has_face){out->face.left=0;out->face.top=0;out->face.right=w;out->face.bottom=h;}
    return 1;
}
void image_free(Picture *p){if(p->bgra)free(p->bgra);p->bgra=NULL;p->w=p->h=0;p->face_count=0;p->has_face=0;}
