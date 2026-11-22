/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#include <stdio.h>
#include <string.h>
#include "viewer.h"

#define CACHE_CAPACITY 5

/* 中文说明：检查指定照片的裁剪结果是否满足人脸边距要求。 */
static int crop_keeps_margin_for(const Picture *p,int tw,int th){
    RECT crop,face;int cw,ch,maxx,maxy,left,top,right,bottom,can_x,can_y,can_face_x,can_face_y,mx,my;
    if(!p->face_count)return 1;
    face=p->faces[0];face_layout_crop(p->w,p->h,p->faces,p->face_count,tw,th,&crop);
    cw=crop.right-crop.left;ch=crop.bottom-crop.top;
    if((int64_t)cw*th>(int64_t)ch*tw){int nw=(int)((int64_t)ch*tw/th);crop.left+=(cw-nw)/2;crop.right=crop.left+nw;}
    else{int nh=(int)((int64_t)cw*th/tw);crop.top+=(ch-nh)/2;crop.bottom=crop.top+nh;}
    cw=crop.right-crop.left;ch=crop.bottom-crop.top;maxx=p->w-cw;maxy=p->h-ch;
    mx=(MYSEE_FACE_CROP_MARGIN*cw+tw-1)/tw;my=(MYSEE_FACE_CROP_MARGIN*ch+th-1)/th;
    left=face.left-mx;top=face.top-my;right=face.right+mx;bottom=face.bottom+my;
    can_x=left>=0&&right<=p->w&&right-cw<=left;
    can_y=top>=0&&bottom<=p->h&&bottom-ch<=top;
    can_face_x=face.left>=0&&face.right<=p->w&&face.right-cw<=face.left;
    can_face_y=face.top>=0&&face.bottom<=p->h&&face.bottom-ch<=face.top;
    if((can_face_x&&(crop.left>face.left||crop.right<face.right))||
       (can_face_y&&(crop.top>face.top||crop.bottom<face.bottom))||
       (can_x&&(crop.left>left||crop.right<right))||(can_y&&(crop.top>top||crop.bottom<bottom))){
        wprintf(L"  crop-check %dx%d crop=(%d,%d)-(%d,%d) face=(%d,%d)-(%d,%d) margin=(%d,%d) feasible=(%d,%d)\n",tw,th,crop.left,crop.top,crop.right,crop.bottom,face.left,face.top,face.right,face.bottom,mx,my,can_x,can_y);return 0;
    }
    return 1;
}

/* 中文说明：运行人脸裁剪边距回归用例。 */
static int crop_keeps_margin(const Picture *p){
    return crop_keeps_margin_for(p,1920,1080)&&
        crop_keeps_margin_for(p,384,1080)&&
        crop_keeps_margin_for(p,1080,1080);
}

/* 中文说明：批量检测指定目录照片的人脸框及显示格裁剪结果。 */
int wmain(int argc,wchar_t **argv){
    wchar_t pattern[MAX_PATH],path[MAX_PATH];
    WIN32_FIND_DATAW fd;HANDLE find;Picture cache[CACHE_CAPACITY]={{0}},picture={0};
    LARGE_INTEGER freq,start,stop;int photos=0,decoded=0,cached=0;ULONGLONG total_ms=0;
    if(argc!=2)return 2;
    swprintf(pattern,MAX_PATH,L"%ls\\*",argv[1]);
    find=FindFirstFileW(pattern,&fd);if(find==INVALID_HANDLE_VALUE){wprintf(L"folder_open_failed\n");return 3;}
    QueryPerformanceFrequency(&freq);
    do{
        size_t len=wcslen(fd.cFileName);int is_jpg;if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY||len<4)continue;
        is_jpg=!_wcsicmp(fd.cFileName+len-4,L".jpg");
        if(!is_jpg&&(len<5||_wcsicmp(fd.cFileName+len-5,L".jpeg")))continue;
        photos++;swprintf(path,MAX_PATH,L"%ls\\%ls",argv[1],fd.cFileName);
        QueryPerformanceCounter(&start);
        if(image_load(path,&picture)){
            QueryPerformanceCounter(&stop);total_ms+=(ULONGLONG)((stop.QuadPart-start.QuadPart)*1000/freq.QuadPart);decoded++;
            wprintf(L"%ls: %dx%d face=%d margin16=%ls\n",fd.cFileName,picture.w,picture.h,picture.face_count,crop_keeps_margin(&picture)?L"yes":L"no");
            if(!crop_keeps_margin(&picture)){image_free(&picture);FindClose(find);for(int i=0;i<cached;i++)image_free(&cache[i]);return 4;}
            if(cached<CACHE_CAPACITY){cache[cached++]=picture;memset(&picture,0,sizeof(picture));}
            image_free(&picture);
        }else{
            QueryPerformanceCounter(&stop);total_ms+=(ULONGLONG)((stop.QuadPart-start.QuadPart)*1000/freq.QuadPart);
            wprintf(L"%ls: decode_failed\n",fd.cFileName);
        }
    }while(FindNextFileW(find,&fd));
    FindClose(find);
    for(int i=0;i<cached;i++)image_free(&cache[i]);
    wprintf(L"photos=%d decoded=%d cached_simultaneously=%d load_time=%llu ms\n",photos,decoded,cached,total_ms);
    if(photos==0||decoded!=photos||cached!=(photos<CACHE_CAPACITY?photos:CACHE_CAPACITY))return 1;
    wprintf(L"PASS\n");return 0;
}
