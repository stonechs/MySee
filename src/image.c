/* 文件说明：JPEG 读取、像素缩放、人脸分析调用及图像缓存释放。 */
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#define STBI_NO_SIMD
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "viewer.h"
#include <stdlib.h>

#define MYSEE_MAX_INPUT_PIXELS 64000000ULL
#define MYSEE_MAX_OUTPUT_EDGE 2560

/* 中文说明：将 RGB 图像缩放并转换为 BGRA 缓存格式。 */
static void downsample_bgra(const unsigned char *rgb,int sw,int sh,unsigned char *bgra,int dw,int dh) {
    int x,y;
    for(y=0;y<dh;y++){
        int y0=(int)((int64_t)y*sh/dh),y1=(int)((int64_t)(y+1)*sh/dh),sy;
        if(y1<=y0)y1=y0+1;
        for(x=0;x<dw;x++){
            int x0=(int)((int64_t)x*sw/dw),x1=(int)((int64_t)(x+1)*sw/dw),sx;
            unsigned int r=0,g=0,b=0,n=0;
            size_t out=((size_t)y*dw+x)*4;
            if(x1<=x0)x1=x0+1;
            for(sy=y0;sy<y1;sy++)for(sx=x0;sx<x1;sx++){
                size_t in=((size_t)sy*sw+sx)*3;
                r+=rgb[in];g+=rgb[in+1];b+=rgb[in+2];n++;
            }
            bgra[out]=(unsigned char)(b/n);bgra[out+1]=(unsigned char)(g/n);
            bgra[out+2]=(unsigned char)(r/n);bgra[out+3]=0;
        }
    }
}

/* 中文说明：读取并解码 JPEG、缩放缓存图像并执行人脸检测。 */
int image_load(const wchar_t *path, Picture *out) {
    HANDLE f; LARGE_INTEGER n; DWORD got; unsigned char *src,*rgb; int w,h,c,dw,dh; size_t pixels;
    out->bgra=NULL;out->w=out->h=out->face_count=out->has_face=0;
    f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE) return 0;
    if(!GetFileSizeEx(f,&n)||n.QuadPart<=0||n.QuadPart>64*1024*1024){CloseHandle(f);return 0;}
    src=(unsigned char*)malloc((size_t)n.QuadPart);
    if(!src){CloseHandle(f);return 0;}
    if(!ReadFile(f,src,(DWORD)n.QuadPart,&got,NULL)||got!=(DWORD)n.QuadPart){free(src);CloseHandle(f);return 0;}
    CloseHandle(f);
    if(!stbi_info_from_memory(src,(int)n.QuadPart,&w,&h,&c)||w<=0||h<=0||
       (uint64_t)w*(uint64_t)h>MYSEE_MAX_INPUT_PIXELS){free(src);return 0;}
    rgb=stbi_load_from_memory(src,(int)n.QuadPart,&w,&h,&c,3);free(src);
    if(!rgb||w<=0||h<=0||(uint64_t)w*(uint64_t)h>MYSEE_MAX_INPUT_PIXELS){if(rgb)stbi_image_free(rgb);return 0;}
    dw=w;dh=h;
    if(dw>MYSEE_MAX_OUTPUT_EDGE||dh>MYSEE_MAX_OUTPUT_EDGE){
        if(dw>=dh){dh=(int)((int64_t)dh*MYSEE_MAX_OUTPUT_EDGE/dw);dw=MYSEE_MAX_OUTPUT_EDGE;}
        else{dw=(int)((int64_t)dw*MYSEE_MAX_OUTPUT_EDGE/dh);dh=MYSEE_MAX_OUTPUT_EDGE;}
        if(dw<1)dw=1;if(dh<1)dh=1;
    }
    pixels=(size_t)dw*dh;out->bgra=(unsigned char*)malloc(pixels*4);
    if(!out->bgra){stbi_image_free(rgb);return 0;}
    downsample_bgra(rgb,w,h,out->bgra,dw,dh);stbi_image_free(rgb);
    out->w=dw;out->h=dh;out->has_face=0;out->face_count=0;
    out->face_count=face_detect(out,&out->face,out->faces,MYSEE_MAX_FACES);out->has_face=out->face_count>0;
    if(!out->has_face){out->face.left=0;out->face.top=0;out->face.right=w;out->face.bottom=h;}
    return 1;
}
/* 中文说明：释放图像像素缓存并清空图片状态。 */
void image_free(Picture *p){if(p->bgra)free(p->bgra);p->bgra=NULL;p->w=p->h=0;p->face_count=0;p->has_face=0;}
