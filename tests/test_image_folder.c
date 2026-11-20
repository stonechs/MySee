#include <stdio.h>
#include <string.h>
#include "viewer.h"

#define CACHE_CAPACITY 5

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
            wprintf(L"%ls: %dx%d face=%d\n",fd.cFileName,picture.w,picture.h,picture.face_count);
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
