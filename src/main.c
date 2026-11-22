/* 文件说明：Win32 窗口、媒体列表、异步照片加载、幻灯片、菜单与绘制流程。 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#ifndef MYSEE_NO_MF
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include "gpu_video.h"
#endif
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "viewer.h"
#include "layouts.h"
#include "slide_control.h"
#include "video_crop.h"
#include "photo_order.h"
#include "audio.h"

#define MAX_ITEMS 512
#define TIMER_ID 1
#define WM_APP_PICTURES_READY (WM_APP+1)
#define MENU_CMD_FULLSCREEN 100
#define MENU_CMD_RANDOM 101
#define MENU_CMD_LAYOUT_BASE 200
#define MENU_CMD_SLIDE_BASE 300
typedef struct { wchar_t path[MAX_PATH]; int video; } Item;
typedef struct PhotoRequest PhotoRequest;
typedef struct PhotoResult PhotoResult;
struct PhotoRequest { unsigned long generation; int target,path_count,start_cursor,photo_total,random_order; wchar_t paths[][MAX_PATH]; };
struct PhotoResult { PhotoResult *next; unsigned long generation; int count,attempts,start_cursor,photo_total,random_order; Picture pics[MYSEE_LAYOUT_MAX_CELLS]; };
#define PHOTO_THREAD_SLOTS 1
static Item *items;static int item_count,photo_count,video_count;static wchar_t active_folder[MAX_PATH];
static Picture pics[MYSEE_LAYOUT_MAX_CELLS];static int pic_count,photo_cursor,layout_id,video_phase,fullscreen=1,video_cursor,photo_random;static int photo_order[MAX_ITEMS];static uint32_t photo_random_state;
static HANDLE photo_threads[PHOTO_THREAD_SLOTS];static CRITICAL_SECTION photo_result_lock;static PhotoResult *photo_result_head,*photo_result_tail;static unsigned long photo_generation;static volatile LONG photo_shutting_down;static int photo_load_pending;
static int slide_transition_pending,pending_layout_id,pending_video_phase,video_frozen;
static int show_face_debug;
#ifdef MYSEE_TRACE_FACE
static HANDLE trace_face_log=INVALID_HANDLE_VALUE;
#endif
static int gpu_scene_dirty=1,gpu_stats_pending;
static unsigned int slide_seconds=5;
static int video_gpu;
static wchar_t current_video_path[MAX_PATH];
static ULONGLONG video_frame_seq,video_painted_seq,stats_tick,stats_frame_base,stats_present_count;
static DWORD stats_fps,stats_cpu_tenths;
static FILETIME stats_last_kernel,stats_last_user;
static HWND hwnd;
#ifndef MYSEE_NO_MF
static IMFSourceReader *reader;
static IMFSample *video_sample;
#define MYSEE_READER_OPEN (reader!=NULL)
#else
#define MYSEE_READER_OPEN 0
#endif
static unsigned char *video_pixels;static int vw,vh,vstride;
static ULONGLONG next_slide,video_due,video_clock_start;static DWORD video_start_tick;static int video_have_clock,audio_started;
#ifndef MYSEE_NO_MF
static LONGLONG video_first_timestamp;static int mf_started;
#endif
static void advance_slide(void);
static void set_fullscreen(int yes);
/* ===== 路径处理与媒体目录扫描 ===== */
/* 中文说明：安全复制路径并保证目标缓冲区以零结尾。 */
static void path_copy(wchar_t*d,const wchar_t*s){size_t i=0;if(!s){d[0]=0;return;}while(i<MAX_PATH-1&&s[i]){d[i]=s[i];i++;}d[i]=0;}
/* 中文说明：拼接目录和文件名并检查路径容量。 */
static void path_join(wchar_t*d,const wchar_t*a,const wchar_t*b){size_t i=0,j=0;while(i<MAX_PATH-1&&a[i]){d[i]=a[i];i++;}if(i&&i<MAX_PATH-1&&d[i-1]!=L'\\'&&d[i-1]!=L'/')d[i++]=L'\\';while(i<MAX_PATH-1&&b[j])d[i++]=b[j++];d[i]=0;}
/* 中文说明：解析命令行中的播放目录参数。 */
static void parse_folder_arg(wchar_t*d,const wchar_t*s){size_t i=0;if(!s||!*s){d[0]=0;return;}while(*s==L' '||*s==L'\t')s++;if(*s==L'"')s++;while(i<MAX_PATH-1&&s[i]&&s[i]!=L'"'&&s[i]!=L' '&&s[i]!=L'\t'){d[i]=s[i];i++;}d[i]=0;}
/* 中文说明：不区分大小写地检查文件名后缀。 */
static int endswith(const wchar_t*s,const wchar_t*ext){size_t a=wcslen(s),b=wcslen(ext);return a>=b&&!lstrcmpiW(s+a-b,ext);}
/* 中文说明：枚举目录并把支持的媒体加入候选列表。 */
static void scan_dir_into(Item*dst,int*total,int*photos,int*videos,const wchar_t*dir){WIN32_FIND_DATAW fd;wchar_t pat[MAX_PATH];HANDLE h;path_join(pat,dir,L"*");h=FindFirstFileW(pat,&fd);if(h==INVALID_HANDLE_VALUE)return;do{int v;if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;v=endswith(fd.cFileName,L".mp4");if(!v&&!endswith(fd.cFileName,L".jpg")&&!endswith(fd.cFileName,L".jpeg"))continue;if(*total>=MAX_ITEMS)break;path_join(dst[*total].path,dir,fd.cFileName);dst[*total].video=v;(*total)++;if(v)(*videos)++;else(*photos)++;}while(FindNextFileW(h,&fd));FindClose(h);}
/* 中文说明：按媒体路径比较条目以便排序。 */
static int item_compare(const void*a,const void*b){const Item*x=(const Item*)a,*y=(const Item*)b;return lstrcmpiW(x->path,y->path);}
/* 中文说明：扫描目录并建立排序后的媒体列表。 */
static Item*scan_folder(const wchar_t*dir,int*total,int*photos,int*videos){Item*found=(Item*)calloc(MAX_ITEMS,sizeof(Item));if(!found)return NULL;*total=*photos=*videos=0;scan_dir_into(found,total,photos,videos,dir);qsort(found,*total,sizeof(Item),item_compare);return found;}
/* 中文说明：设置旧式 Windows 文件夹树的初始目录。 */
static int CALLBACK folder_browse_callback(HWND dialog,UINT message,LPARAM lparam,LPARAM data){(void)lparam;if(message==BFFM_INITIALIZED&&data)SendMessageW(dialog,BFFM_SETSELECTIONW,TRUE,data);return 0;}
/* 中文说明：显示系统原生文件夹树并读取用户选择。 */
static int choose_folder(HWND owner,const wchar_t*initial,wchar_t*out){BROWSEINFOW bi;PIDLIST_ABSOLUTE id;wchar_t display[MAX_PATH];ZeroMemory(&bi,sizeof(bi));bi.hwndOwner=owner;bi.pszDisplayName=display;bi.lpszTitle=L"选择要播放图片的文件夹";bi.ulFlags=BIF_RETURNONLYFSDIRS;bi.lpfn=folder_browse_callback;bi.lParam=(LPARAM)(initial&&*initial?initial:NULL);id=SHBrowseForFolderW(&bi);if(!id)return 0;if(!SHGetPathFromIDListW(id,out)){CoTaskMemFree(id);return 0;}CoTaskMemFree(id);return out[0]!=0;}
/* 中文说明：按播放顺序返回第 N 个符合类型的媒体项。 */
static int find_nth(int video,int n){int i;for(i=0;i<item_count;i++)if(items[i].video==video){if(!n--)return i;}return -1;}
/* ===== 照片请求、后台加载与结果提交 ===== */
/* 中文说明：释放后台照片加载结果及图像数据。 */
static void free_photo_result(PhotoResult*r){int i;if(!r)return;for(i=0;i<r->count;i++)image_free(&r->pics[i]);free(r);}
/* 中文说明：异步解码幻灯片照片并发送完成消息。 */
static DWORD WINAPI photo_loader(void*arg){PhotoRequest*q=(PhotoRequest*)arg;PhotoResult*r=(PhotoResult*)calloc(1,sizeof(PhotoResult));int k;if(r){r->generation=q->generation;r->start_cursor=q->start_cursor;r->photo_total=q->photo_total;r->random_order=q->random_order;for(k=0;k<q->path_count&&r->count<q->target&&InterlockedCompareExchange(&photo_shutting_down,0,0)==0;k++){int ix=q->random_order?q->start_cursor+k:(q->start_cursor+k)%q->photo_total;if(image_load(q->paths[ix],&r->pics[r->count]))r->count++;r->attempts=k+1;}EnterCriticalSection(&photo_result_lock);if(photo_result_tail)photo_result_tail->next=r;else photo_result_head=r;photo_result_tail=r;LeaveCriticalSection(&photo_result_lock);if(hwnd)PostMessageW(hwnd,WM_APP_PICTURES_READY,0,0);}free(q);return 0;}
/* 中文说明：回收已结束的照片加载线程句柄。 */
static void reap_photo_threads(void){int i;DWORD code;for(i=0;i<PHOTO_THREAD_SLOTS;i++)if(photo_threads[i]&&GetExitCodeThread(photo_threads[i],&code)&&code!=STILL_ACTIVE){CloseHandle(photo_threads[i]);photo_threads[i]=NULL;}}
/* 中文说明：释放当前布局中已加载的图片。 */
static void free_pictures(void){int i;for(i=0;i<pic_count;i++)image_free(&pics[i]);pic_count=0;}
/* 中文说明：判断视频适配布局时是否会裁掉过多画面。 */
static int video_crop_too_severe_for_layout(int width,int height,int target_layout){RECT bounds,cell;if(!hwnd||target_layout<0||target_layout>=MYSEE_LAYOUT_COUNT)return 0;GetClientRect(hwnd,&bounds);if(bounds.right<=0||bounds.bottom<=0)return 0;cell=mysee_layout_cell(bounds,target_layout,0);return video_crop_too_severe(width,height,cell.right-cell.left,cell.bottom-cell.top);}
/* 中文说明：创建后台照片加载请求并登记线程状态。 */
static int start_photo_request(void){PhotoRequest*q;size_t bytes;int i,slot=-1,request_layout=slide_transition_pending?pending_layout_id:layout_id,request_video=slide_transition_pending?pending_video_phase:video_phase,target=mysee_layout_slots(request_layout),path_count;if(!photo_load_pending)return 0;if(request_video&&target>0)target--;if(!photo_count||target<=0){photo_load_pending=0;return 0;}reap_photo_threads();for(i=0;i<PHOTO_THREAD_SLOTS;i++)if(!photo_threads[i]){slot=i;break;}if(slot<0)return -1;path_count=photo_random?photo_count-photo_cursor:photo_count;if(path_count<0)path_count=0;bytes=sizeof(PhotoRequest)+(size_t)photo_count*sizeof(q->paths[0]);q=(PhotoRequest*)malloc(bytes);if(!q){photo_load_pending=0;return 0;}q->generation=photo_generation;q->target=target;q->path_count=path_count;q->start_cursor=photo_cursor;q->photo_total=photo_count;q->random_order=photo_random;for(i=0;i<photo_count;i++){int idx=find_nth(0,photo_order[i]);if(idx>=0)path_copy(q->paths[i],items[idx].path);else q->paths[i][0]=0;}photo_threads[slot]=CreateThread(NULL,0,photo_loader,q,0,NULL);if(!photo_threads[slot]){free(q);photo_load_pending=0;return 0;}photo_load_pending=0;return 1;}
/* 中文说明：请求当前布局所需图片并合并过时请求。 */
static void request_pictures(void){int target=mysee_layout_slots(layout_id);if(video_phase&&target>0)target--;photo_generation++;photo_load_pending=photo_count>0&&target>0;if(start_photo_request()==0&&photo_load_pending)photo_load_pending=0;gpu_scene_dirty=1;InvalidateRect(hwnd,NULL,FALSE);}
/* 中文说明：切换顺序或随机模式并重建播放索引。 */
static void toggle_photo_order(void){int old_random=photo_random,target,active=0;LARGE_INTEGER qpc;if(old_random){int next=photo_cursor<photo_count?photo_order[photo_cursor]:0;photo_random=0;mysee_photo_order_reset(photo_order,photo_count);photo_cursor=next;}else{photo_random=1;QueryPerformanceCounter(&qpc);photo_random_state=(uint32_t)qpc.LowPart^(uint32_t)qpc.HighPart^GetTickCount()^(uint32_t)(uintptr_t)hwnd;mysee_photo_order_reset(photo_order,photo_count);mysee_photo_order_shuffle(photo_order,photo_count,&photo_random_state);photo_cursor=0;}if(photo_threads[0])active=1;if(slide_transition_pending||active){photo_generation++;target=mysee_layout_slots(slide_transition_pending?pending_layout_id:layout_id);if((slide_transition_pending?pending_video_phase:video_phase)&&target>0)target--;photo_load_pending=photo_count>0&&target>0;if(start_photo_request()==0&&photo_load_pending)photo_load_pending=0;}gpu_scene_dirty=1;InvalidateRect(hwnd,NULL,FALSE);}
static void commit_slide_transition(void);
/* 中文说明：接收后台图片结果并提交到主线程显示。 */
static void accept_photo_results(void){PhotoResult*list,*r;EnterCriticalSection(&photo_result_lock);list=photo_result_head;photo_result_head=photo_result_tail=NULL;LeaveCriticalSection(&photo_result_lock);while(list){r=list;list=r->next;r->next=NULL;if(!photo_shutting_down&&r->generation==photo_generation){int usable=r->count>0,target=slide_transition_pending?mysee_layout_slots(pending_layout_id):0;if(slide_transition_pending&&pending_video_phase&&target>0)target--;if(r->photo_total>0){int next=r->start_cursor+r->attempts;if(r->random_order&&next>=r->photo_total){photo_cursor=0;mysee_photo_order_shuffle(photo_order,photo_count,&photo_random_state);}else photo_cursor=next%r->photo_total;}if(usable){int i;if(slide_transition_pending&&r->count<target){for(i=0;i<pic_count&&r->count<target;i++){r->pics[r->count++]=pics[i];pics[i].bgra=NULL;}}free_pictures();pic_count=r->count;for(i=0;i<pic_count;i++){pics[i]=r->pics[i];r->pics[i].bgra=NULL;}if(slide_transition_pending)commit_slide_transition();}else if(slide_transition_pending&&target<=0)commit_slide_transition();else if(slide_transition_pending){slide_transition_pending=0;next_slide=video_phase?0:(slide_seconds?GetTickCount64()+(ULONGLONG)slide_seconds*1000:0);}gpu_scene_dirty=1;gpu_stats_pending=1;InvalidateRect(hwnd,NULL,FALSE);}free_photo_result(r);}}
/* 中文说明：等待并回收照片加载线程。 */
static void wait_photo_threads(void){int i;for(i=0;i<PHOTO_THREAD_SLOTS;i++)if(photo_threads[i]){WaitForSingleObject(photo_threads[i],INFINITE);CloseHandle(photo_threads[i]);photo_threads[i]=NULL;}accept_photo_results();}
/* ===== 视频解码、帧读取与资源生命周期 ===== */
#ifdef MYSEE_NO_MF
/* 中文说明：释放当前视频读取器、样本和关联音频。 */
static void release_video(void){free(video_pixels);video_pixels=NULL;vw=vh=vstride=0;video_frozen=0;}
/* 中文说明：打开视频并准备解码和显示。 */
static int open_video(void){return 0;}
/* 中文说明：读取并显示下一帧视频样本。 */
static int read_video(void){return 0;}
#else
/* 中文说明：释放当前视频读取器、样本和关联音频。 */
static void release_video(void){audio_stop();audio_started=0;video_start_tick=0;video_frozen=0;if(video_sample){IMFSample_Release(video_sample);video_sample=NULL;}if(reader){IMFSourceReader_Release(reader);reader=NULL;}free(video_pixels);video_pixels=NULL;vw=vh=vstride=0;video_gpu=0;}
/* 中文说明：保留视频最后一帧，等待幻灯片切换。 */
static void hold_video_frame(void){audio_stop();audio_started=0;if(reader){IMFSourceReader_Release(reader);reader=NULL;}video_start_tick=0;video_have_clock=0;video_frozen=1;}
/* 中文说明：打开 Media Foundation 软件解码回退路径。 */
static int open_software_video(const wchar_t*path){IMFAttributes*a=NULL;IMFMediaType*t=NULL;HRESULT hr;UINT64 z=0;hr=MFCreateAttributes(&a,1);if(SUCCEEDED(hr))hr=IMFAttributes_SetUINT32(a,&MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE);if(SUCCEEDED(hr))hr=MFCreateSourceReaderFromURL(path,a,&reader);if(a)IMFAttributes_Release(a);if(FAILED(hr)){release_video();return 0;}IMFSourceReader_SetStreamSelection(reader,MF_SOURCE_READER_ALL_STREAMS,FALSE);hr=IMFSourceReader_SetStreamSelection(reader,MF_SOURCE_READER_FIRST_VIDEO_STREAM,TRUE);if(SUCCEEDED(hr))hr=MFCreateMediaType(&t);if(SUCCEEDED(hr))hr=IMFMediaType_SetGUID(t,&MF_MT_MAJOR_TYPE,&MFMediaType_Video);if(SUCCEEDED(hr))hr=IMFMediaType_SetGUID(t,&MF_MT_SUBTYPE,&MFVideoFormat_RGB32);if(SUCCEEDED(hr))hr=IMFSourceReader_SetCurrentMediaType(reader,MF_SOURCE_READER_FIRST_VIDEO_STREAM,NULL,t);if(t){IMFMediaType_Release(t);t=NULL;}if(FAILED(hr)){release_video();return 0;}hr=IMFSourceReader_GetCurrentMediaType(reader,MF_SOURCE_READER_FIRST_VIDEO_STREAM,&t);if(SUCCEEDED(hr))hr=IMFMediaType_GetUINT64(t,&MF_MT_FRAME_SIZE,&z);if(SUCCEEDED(hr))IMFMediaType_GetUINT32(t,&MF_MT_DEFAULT_STRIDE,(UINT32*)&vstride);if(t)IMFMediaType_Release(t);if(FAILED(hr)){release_video();return 0;}vw=(int)(z>>32);vh=(int)z;if(vstride<0)vstride=-vstride;if(vw<=0||vh<=0){release_video();return 0;}video_pixels=(unsigned char*)malloc((size_t)vw*vh*4);if(!video_pixels){release_video();return 0;}video_gpu=0;video_have_clock=0;video_due=0;return 1;}
/* 中文说明：打开视频并准备解码和显示。 */
static int open_video(void){IMFSourceReader*gr=NULL;int attempt,idx=-1;if(!video_count)return 0;release_video();video_have_clock=0;video_due=0;for(attempt=0;attempt<video_count;attempt++){idx=find_nth(1,video_cursor);video_cursor=(video_cursor+1)%video_count;if(idx<0)continue;path_copy(current_video_path,items[idx].path);if(gpu_video_open_reader(current_video_path,&gr,&vw,&vh)){reader=gr;video_gpu=1;if(video_crop_too_severe_for_layout(vw,vh,layout_id)){release_video();continue;}return 1;}if(open_software_video(current_video_path)){if(video_crop_too_severe_for_layout(vw,vh,layout_id)){release_video();continue;}return 1;}release_video();}return 0;}
/* 中文说明：读取并显示下一帧视频样本。 */
static int read_video(void){IMFSample*s=NULL;IMFMediaBuffer*b=NULL;BYTE*data=NULL;DWORD flags=0,max=0,cur=0;LONGLONG timestamp=0;HRESULT hr;int updated=0;if(video_frozen||!reader||(!video_gpu&&!video_pixels))return 0;hr=IMFSourceReader_ReadSample(reader,MF_SOURCE_READER_FIRST_VIDEO_STREAM,0,NULL,&flags,&timestamp,&s);if(FAILED(hr)){if(s)IMFSample_Release(s);if(video_gpu){release_video();if(open_software_video(current_video_path)){InvalidateRect(hwnd,NULL,FALSE);return 0;}}hold_video_frame();if(!slide_transition_pending)advance_slide();return 0;}if(flags&MF_SOURCE_READERF_ENDOFSTREAM){if(s)IMFSample_Release(s);hold_video_frame();if(!slide_transition_pending)advance_slide();return 0;}if(!s)return 0;if(video_gpu){if(video_sample)IMFSample_Release(video_sample);video_sample=s;s=NULL;updated=1;}else{if(SUCCEEDED(IMFSample_ConvertToContiguousBuffer(s,&b))&&b){hr=IMFMediaBuffer_Lock(b,&data,&max,&cur);if(SUCCEEDED(hr)){if(cur>=(DWORD)(vstride*vh)){int y;for(y=0;y<vh;y++)memcpy(video_pixels+(size_t)y*vw*4,data+(size_t)y*vstride,vw*4);updated=1;}IMFMediaBuffer_Unlock(b);}IMFMediaBuffer_Release(b);}IMFSample_Release(s);}if(!updated)return 0;video_frame_seq++;if(!video_have_clock){video_first_timestamp=timestamp;video_clock_start=GetTickCount64();video_start_tick=GetTickCount();video_have_clock=1;}if(!audio_started){audio_start(current_video_path);audio_started=1;}video_due=video_clock_start+(ULONGLONG)((timestamp-video_first_timestamp)/10000);return 1;}
#endif
/* ===== 幻灯片切换、媒体选择与菜单命令 ===== */
/* 中文说明：加载当前图片布局需要的图片数据。 */
static void load_pictures(void){request_pictures();}
/* 中文说明：图片就绪后提交切页并保留旧画面直至替换。 */
static void commit_slide_transition(void){int want_video,started;if(!slide_transition_pending)return;want_video=pending_video_phase;if(video_phase&&(!want_video||video_frozen||video_crop_too_severe_for_layout(vw,vh,pending_layout_id))){release_video();video_phase=0;}layout_id=pending_layout_id;if(want_video&&!video_phase){if(open_video())video_phase=1;else{want_video=0;pending_video_phase=0;if(photo_count){photo_generation++;photo_load_pending=1;started=start_photo_request();if(started!=0)return;}}}if(!want_video&&video_phase){release_video();video_phase=0;}slide_transition_pending=0;gpu_scene_dirty=1;gpu_stats_pending=1;next_slide=video_phase?0:(slide_seconds?GetTickCount64()+(ULONGLONG)slide_seconds*1000:0);InvalidateRect(hwnd,NULL,FALSE);}
/* 中文说明：推进幻灯片项目或布局并请求下一组图片。 */
static void advance_slide(void){int base=slide_transition_pending?pending_layout_id:layout_id,next=(base+1)%MYSEE_LAYOUT_COUNT,want_video=video_count&&(!photo_count||next==0||((next+photo_cursor)%2==0)),started;pending_layout_id=next;pending_video_phase=want_video;slide_transition_pending=1;photo_generation++;{int target=mysee_layout_slots(next);if(want_video&&target>0)target--;photo_load_pending=photo_count>0&&target>0;}next_slide=0;started=start_photo_request();if(!photo_load_pending&&started<=0)commit_slide_transition();gpu_scene_dirty=1;gpu_stats_pending=1;InvalidateRect(hwnd,NULL,FALSE);}
/* 中文说明：切换视频展示模式或继续播放序列。 */
static void toggle_video_mode(void){slide_transition_pending=0;photo_generation++;photo_load_pending=0;if(video_phase){release_video();video_phase=0;load_pictures();next_slide=slide_seconds?GetTickCount64()+(ULONGLONG)slide_seconds*1000:0;}else{video_phase=1;if(!open_video()){video_phase=0;load_pictures();next_slide=slide_seconds?GetTickCount64()+(ULONGLONG)slide_seconds*1000:0;}else{int target=mysee_layout_slots(layout_id)-1;while(pic_count>target){image_free(&pics[pic_count-1]);pic_count--;if(photo_count)photo_cursor=(photo_cursor+photo_count-1)%photo_count;}}}gpu_scene_dirty=1;gpu_stats_pending=1;}
/* 中文说明：扫描并切换到用户选择的媒体目录。 */
static void change_folder(HWND owner){wchar_t selected[MAX_PATH];Item*replacement;int total=0,photos=0,videos=0;LARGE_INTEGER qpc;if(!choose_folder(owner,active_folder,selected))return;replacement=scan_folder(selected,&total,&photos,&videos);if(!replacement){MessageBoxW(owner,L"无法读取所选文件夹。",L"MySee",MB_OK|MB_ICONERROR);return;}if(!total){free(replacement);MessageBoxW(owner,L"所选文件夹中没有可播放的 JPG、JPEG 或 MP4 文件。",L"MySee",MB_OK|MB_ICONINFORMATION);return;}photo_generation++;photo_load_pending=0;slide_transition_pending=0;release_video();video_phase=0;video_cursor=0;video_have_clock=0;free(items);items=replacement;item_count=total;photo_count=photos;video_count=videos;path_copy(active_folder,selected);photo_cursor=0;mysee_photo_order_reset(photo_order,photo_count);if(photo_random){QueryPerformanceCounter(&qpc);photo_random_state=(uint32_t)qpc.LowPart^(uint32_t)qpc.HighPart^GetTickCount()^(uint32_t)(uintptr_t)hwnd;mysee_photo_order_shuffle(photo_order,photo_count,&photo_random_state);}if(photo_count){load_pictures();next_slide=slide_seconds?GetTickCount64()+(ULONGLONG)slide_seconds*1000:0;}else{free_pictures();if(video_count&&open_video())video_phase=1;else MessageBoxW(owner,L"所选文件夹没有可播放的媒体。",L"MySee",MB_OK|MB_ICONINFORMATION);}gpu_scene_dirty=1;gpu_stats_pending=1;InvalidateRect(hwnd,NULL,FALSE);}
static const wchar_t*const layout_menu_names[MYSEE_LAYOUT_COUNT]={L"单张",L"双竖条",L"四宫格",L"大图加两小图",L"不对称四图",L"三竖条",L"五竖条"};
static const unsigned int slide_menu_seconds[]={0,1,2,3,4,5,6,7,8,9,10,15,30,60};
/* 中文说明：设置幻灯片间隔，零值停止自动轮播。 */
static void set_slide_interval(unsigned int seconds){slide_seconds=seconds;next_slide=(!video_phase&&seconds)?GetTickCount64()+(ULONGLONG)seconds*1000:0;gpu_stats_pending=1;}
/* 中文说明：切换指定图片布局并请求对应图片。 */
static void select_layout(int target){int slots,started;if(target<0||target>=MYSEE_LAYOUT_COUNT)return;if(target==layout_id&&!slide_transition_pending)return;pending_layout_id=target;pending_video_phase=slide_transition_pending?pending_video_phase:video_phase;if(video_frozen)pending_video_phase=0;slide_transition_pending=1;photo_generation++;slots=mysee_layout_slots(target);if(pending_video_phase&&slots>0)slots--;photo_load_pending=photo_count>0&&slots>0;next_slide=0;started=start_photo_request();if(!photo_load_pending&&started<=0)commit_slide_transition();gpu_scene_dirty=1;gpu_stats_pending=1;InvalidateRect(hwnd,NULL,FALSE);}
/* 中文说明：执行右键菜单的全屏、随机、布局或时间命令。 */
static void dispatch_menu_command(HWND owner,UINT command){if(command==MENU_CMD_FULLSCREEN)set_fullscreen(!fullscreen);else if(command==MENU_CMD_RANDOM)toggle_photo_order();else if(command>=MENU_CMD_LAYOUT_BASE&&command<MENU_CMD_LAYOUT_BASE+MYSEE_LAYOUT_COUNT)select_layout((int)(command-MENU_CMD_LAYOUT_BASE));else if(command>=MENU_CMD_SLIDE_BASE&&command<MENU_CMD_SLIDE_BASE+(sizeof(slide_menu_seconds)/sizeof(slide_menu_seconds[0])))set_slide_interval(slide_menu_seconds[command-MENU_CMD_SLIDE_BASE]);(void)owner;}
/* 中文说明：显示包含播放设置的右键菜单。 */
static void show_context_menu(HWND owner,LPARAM coords){HMENU menu=CreatePopupMenu(),layouts=CreatePopupMenu(),slides=CreatePopupMenu();POINT pt;UINT command=0;unsigned int i;if(!menu||!layouts||!slides){if(menu)DestroyMenu(menu);if(layouts)DestroyMenu(layouts);if(slides)DestroyMenu(slides);return;}AppendMenuW(menu,MF_STRING|(fullscreen?MF_CHECKED:0),MENU_CMD_FULLSCREEN,L"全屏");AppendMenuW(menu,MF_STRING|(photo_random?MF_CHECKED:0),MENU_CMD_RANDOM,L"随机选图");for(i=0;i<MYSEE_LAYOUT_COUNT;i++)AppendMenuW(layouts,MF_STRING|(layout_id==(int)i?MF_CHECKED:0),MENU_CMD_LAYOUT_BASE+i,layout_menu_names[i]);AppendMenuW(menu,MF_POPUP|MF_STRING,(UINT_PTR)layouts,L"布局");for(i=0;i<sizeof(slide_menu_seconds)/sizeof(slide_menu_seconds[0]);i++){wchar_t label[32];UINT flags=MF_STRING|(slide_seconds==slide_menu_seconds[i]?MF_CHECKED:0);if(slide_menu_seconds[i])wsprintfW(label,L"%u 秒",slide_menu_seconds[i]);else lstrcpyW(label,L"0 秒（停止）");AppendMenuW(slides,flags,MENU_CMD_SLIDE_BASE+i,label);}AppendMenuW(menu,MF_POPUP|MF_STRING,(UINT_PTR)slides,L"幻灯片时间");pt.x=(short)LOWORD(coords);pt.y=(short)HIWORD(coords);ClientToScreen(owner,&pt);SetForegroundWindow(owner);command=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD,pt.x,pt.y,0,owner,NULL);if(command)dispatch_menu_command(owner,command);DestroyMenu(menu);PostMessageW(owner,WM_NULL,0,0);}
/* ===== 图片裁剪与人脸保护调试 ===== */
/* 中文说明：计算填满显示格且符合保护条件的源裁剪矩形。 */
static void fit_crop_to_cell(RECT *crop,RECT d){int dw=d.right-d.left,dh=d.bottom-d.top,cw=crop->right-crop->left,ch=crop->bottom-crop->top;if(dw<=0||dh<=0||cw<=0||ch<=0)return;if((int64_t)cw*dh>(int64_t)ch*dw){int nw=(int)((int64_t)ch*dw/dh);if(nw<1)nw=1;crop->left+=(cw-nw)/2;crop->right=crop->left+nw;}else{int nh=(int)((int64_t)cw*dh/dw);if(nh<1)nh=1;crop->top+=(ch-nh)/2;crop->bottom=crop->top+nh;}}
/* 中文说明：根据图片尺寸和保护框计算显示格裁剪区域。 */
static RECT picture_crop_for_cell(const Picture*p,RECT d,RECT*layout_crop){RECT crop={0,0,p->w,p->h};if(p->has_face)face_layout_crop(p->w,p->h,p->faces,p->face_count,d.right-d.left,d.bottom-d.top,&crop);if(layout_crop)*layout_crop=crop;fit_crop_to_cell(&crop,d);return crop;}
#ifdef MYSEE_TRACE_FACE
/* 中文说明：将人脸调试坐标写入诊断日志。 */
static void trace_face_write(HANDLE f,const char*s){DWORD n;if(s&&*s)WriteFile(f,s,(DWORD)lstrlenA(s),&n,NULL);}
/* 中文说明：格式化并记录人脸框或裁剪矩形坐标。 */
static void trace_face_rect(HANDLE f,const char*name,RECT r){char s[192];wsprintfA(s,"%s=(%ld,%ld)-(%ld,%ld) size=%ldx%ld\r\n",name,r.left,r.top,r.right,r.bottom,r.right-r.left,r.bottom-r.top);trace_face_write(f,s);}
static void paint_items(HDC dc,RECT r,int gpu_video_drawn);
/* 中文说明：处理人脸坐标调试命令并输出检查结果。 */
static int trace_face_command(const wchar_t*arg){wchar_t path[MAX_PATH];const wchar_t*p=arg+13;size_t n=0;HANDLE f;Picture pic={0};RECT bounds;HDC ref=NULL,dc=NULL;HBITMAP bmp=NULL;HGDIOBJ old=NULL;int i;char line[256],utf8[MAX_PATH*4];DWORD bytes;while(*p==L' '||*p==L'\t')p++;if(*p==L'"')p++;while(*p&&*p!=L'"'&&*p!=L' '&&*p!=L'\t'&&n<MAX_PATH-1)path[n++]=*p++;path[n]=0;f=CreateFileW(L"MySee_face_trace.log",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);if(f==INVALID_HANDLE_VALUE)return 2;trace_face_log=f;if(!path[0]){trace_face_write(f,"ERROR: missing image path after --trace-face=\r\n");CloseHandle(f);trace_face_log=INVALID_HANDLE_VALUE;return 2;}bytes=WideCharToMultiByte(CP_UTF8,0,path,-1,utf8,sizeof(utf8),NULL,NULL);wsprintfA(line,"image=%s\r\n",bytes>0?utf8:"(path conversion failed)");trace_face_write(f,line);if(!image_load(path,&pic)){trace_face_write(f,"image_load=FAIL\r\n");CloseHandle(f);trace_face_log=INVALID_HANDLE_VALUE;return 3;}wsprintfA(line,"image_load decoded=%dx%d has_face=%d face_count=%d\r\n",pic.w,pic.h,pic.has_face,pic.face_count);trace_face_write(f,line);for(i=0;i<pic.face_count;i++){char name[32];wsprintfA(name,"detector_face[%d]",i);trace_face_rect(f,name,pic.faces[i]);}bounds.left=bounds.top=0;bounds.right=GetSystemMetrics(SM_CXSCREEN);bounds.bottom=GetSystemMetrics(SM_CYSCREEN);trace_face_rect(f,"screen_bounds",bounds);pics[0]=pic;ZeroMemory(&pic,sizeof(pic));pic_count=1;show_face_debug=1;ref=GetDC(NULL);if(ref)dc=CreateCompatibleDC(ref);if(ref)bmp=CreateCompatibleBitmap(ref,bounds.right,bounds.bottom);if(!ref||!dc||!bmp){trace_face_write(f,"offscreen_paint=FAIL\r\n");if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);if(ref)ReleaseDC(NULL,ref);image_free(&pics[0]);pic_count=0;trace_face_write(f,"trace_complete\r\n");CloseHandle(f);trace_face_log=INVALID_HANDLE_VALUE;return 4;}old=SelectObject(dc,bmp);for(i=0;i<MYSEE_LAYOUT_COUNT;i++){layout_id=i;wsprintfA(line,"BEGIN paint_items layout=%d\r\n",i);trace_face_write(f,line);paint_items(dc,bounds,0);}SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);ReleaseDC(NULL,ref);image_free(&pics[0]);pic_count=0;trace_face_write(f,"trace_complete\r\n");CloseHandle(f);trace_face_log=INVALID_HANDLE_VALUE;return 0;}
#endif
/* The JPEG decoder keeps BGRA rows top-down; biHeight is negative to match.
   Microsoft documents the top-left origin for a top-down DIB, but a partial
   StretchDIBits source rectangle with nonzero Y was observed on Windows to use
   the opposite vertical offset. A headless colored-row probe reproduced this
   on x86 and x64; Wine also carries a compatibility workaround for this
   long-standing Windows behavior. Convert our top-origin [top,bottom) crop to
   the offset expected by that path. Keep the buffer top-down: flipping every
   image row would add work and make the storage convention less intuitive.
   If changing this formula, re-test cropped images on Windows and compatibility
   layers; do not infer source-Y behavior from whole-image draws at (0,0). */
/* ===== GDI 场景绘制与诊断叠层 ===== */
/* 中文说明：使用 GDI 将图像源矩形绘制到目标显示格。 */
static void draw_bitmap(HDC dc,RECT d,int sw,int sh,const unsigned char*px,RECT crop){BITMAPINFO bi;int dw=d.right-d.left,dh=d.bottom-d.top,src_y=sh-crop.bottom;ZeroMemory(&bi,sizeof(bi));bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=sw;bi.bmiHeader.biHeight=-sh;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,NULL);{int ret=StretchDIBits(dc,d.left,d.top,dw,dh,crop.left,src_y,crop.right-crop.left,crop.bottom-crop.top,px,&bi,DIB_RGB_COLORS,SRCCOPY);
#ifdef MYSEE_TRACE_FACE
char s[320];wsprintfA(s,"StretchDIBits src_image=%dx%d biHeight=%ld requested_crop=(%ld,%ld)-(%ld,%ld) gdi_src=(%ld,%ld)-(%ld,%ld) dst=(%ld,%ld)-(%ld,%ld) ret=%d\r\n",sw,sh,bi.bmiHeader.biHeight,crop.left,crop.top,crop.right,crop.bottom,crop.left,src_y,crop.right,src_y+crop.bottom-crop.top,d.left,d.top,d.right,d.bottom,ret);trace_face_write(trace_face_log,s);
#endif
(void)ret;}}
/* 中文说明：绘制人脸保护框、裁剪框等调试叠层。 */
static void draw_face_debug(HDC dc,RECT d,const Picture*p,RECT crop){int i,cw=crop.right-crop.left,ch=crop.bottom-crop.top,save=SaveDC(dc);HPEN face_pen=CreatePen(PS_SOLID,2,RGB(0,255,0)),crop_pen=CreatePen(PS_SOLID,2,RGB(255,40,40));HGDIOBJ oldpen=SelectObject(dc,face_pen),oldbrush=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));IntersectClipRect(dc,d.left,d.top,d.right,d.bottom);for(i=0;i<p->face_count;i++){RECT f=p->faces[i],o;o.left=d.left+(int)((int64_t)(f.left-crop.left)*(d.right-d.left)/cw);o.right=d.left+(int)((int64_t)(f.right-crop.left)*(d.right-d.left)/cw);o.top=d.top+(int)((int64_t)(f.top-crop.top)*(d.bottom-d.top)/ch);o.bottom=d.top+(int)((int64_t)(f.bottom-crop.top)*(d.bottom-d.top)/ch);
#ifdef MYSEE_TRACE_FACE
{char s[320];wsprintfA(s,"paint overlay face[%d]=(%ld,%ld)-(%ld,%ld) cell=(%ld,%ld)-(%ld,%ld) crop=(%ld,%ld)-(%ld,%ld) overlay=(%ld,%ld)-(%ld,%ld)\r\n",i,f.left,f.top,f.right,f.bottom,d.left,d.top,d.right,d.bottom,crop.left,crop.top,crop.right,crop.bottom,o.left,o.top,o.right,o.bottom);trace_face_write(trace_face_log,s);}
#endif
if(o.right>d.left&&o.left<d.right&&o.bottom>d.top&&o.top<d.bottom)Rectangle(dc,o.left,o.top,o.right,o.bottom);}SelectObject(dc,crop_pen);Rectangle(dc,d.left,d.top,d.right,d.bottom);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,0));{wchar_t label[80];wsprintfW(label,L"protect=%d margin=%d crop=(%d,%d)-(%d,%d)",p->face_count,MYSEE_FACE_CROP_MARGIN,crop.left,crop.top,crop.right,crop.bottom);TextOutW(dc,d.left+8,d.top+8,label,lstrlenW(label));}RestoreDC(dc,save);DeleteObject(face_pen);DeleteObject(crop_pen);}
/* 中文说明：格式化帧率或时间统计值。 */
static ULONGLONG ft_value(FILETIME t){ULARGE_INTEGER v;v.LowPart=t.dwLowDateTime;v.HighPart=t.dwHighDateTime;return v.QuadPart;}
/* 中文说明：绘制 FPS、CPU 和视频调试信息。 */
static void draw_stats(HDC dc){ULONGLONG now=GetTickCount64();FILETIME c,e,k,u;wchar_t a[96],b[96];int save;if(!show_face_debug)return;if(!stats_tick){GetProcessTimes(GetCurrentProcess(),&c,&e,&stats_last_kernel,&stats_last_user);stats_tick=now;stats_frame_base=stats_present_count;}if(now-stats_tick>=1000&&GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u)){ULONGLONG cpu=(ft_value(k)-ft_value(stats_last_kernel))+(ft_value(u)-ft_value(stats_last_user));SYSTEM_INFO si;GetSystemInfo(&si);stats_cpu_tenths=(DWORD)(cpu*1000/((now-stats_tick)*10000ULL*(si.dwNumberOfProcessors?si.dwNumberOfProcessors:1)));stats_fps=(DWORD)((stats_present_count-stats_frame_base)*1000/(now-stats_tick));stats_tick=now;stats_frame_base=stats_present_count;stats_last_kernel=k;stats_last_user=u;}save=SaveDC(dc);SetBkMode(dc,OPAQUE);SetBkColor(dc,RGB(0,0,0));SetTextColor(dc,RGB(255,255,0));wsprintfW(a,L"FPS: %lu   CPU(app): %lu.%lu%%",(unsigned long)stats_fps,(unsigned long)(stats_cpu_tenths/10),(unsigned long)(stats_cpu_tenths%10));TextOutW(dc,16,16,a,lstrlenW(a));if(video_phase)lstrcpyW(b,video_gpu?L"Decoder: DXVA requested; GPU frame path":L"Decoder: Media Foundation software fallback");else lstrcpyW(b,L"Decoder: idle");TextOutW(dc,16,38,b,lstrlenW(b));RestoreDC(dc,save);}
/* 中文说明：绘制当前布局中的视频帧和图片格子。 */
static void paint_items(HDC dc,RECT r,int gpu_video_drawn){int n=mysee_layout_slots(layout_id),i,video_slot=video_phase?0:-1;if(!gpu_video_drawn)FillRect(dc,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));for(i=0;i<n;i++){RECT d=mysee_layout_cell(r,layout_id,i),crop={0,0,0,0};const unsigned char*px=NULL;int sw=0,sh=0,pi;if(gpu_video_drawn&&video_slot==0&&i==0)continue;if(video_slot==0&&i==0&&video_pixels){px=video_pixels;sw=vw;sh=vh;crop.right=sw;crop.bottom=sh;}else{pi=i-(video_slot==0?1:0);if(pi>=0&&pi<pic_count){Picture*p=&pics[pi];px=p->bgra;sw=p->w;sh=p->h;}}if(!px)continue;pi=i-(video_slot==0?1:0);{Picture*p=(pi>=0&&pi<pic_count)?&pics[pi]:NULL;if(p)crop=picture_crop_for_cell(p,d,NULL);else fit_crop_to_cell(&crop,d);draw_bitmap(dc,d,sw,sh,px,crop);if(show_face_debug&&p)draw_face_debug(dc,d,p,crop);}}}
/* 中文说明：处理窗口重绘并显示当前画面。 */
static void paint(HWND w){
    PAINTSTRUCT ps;HDC target=BeginPaint(w,&ps),dc;RECT r;HBITMAP backbmp;HGDIOBJ oldbmp;
    GetClientRect(w,&r);
#ifndef MYSEE_NO_MF
    if(video_gpu&&video_sample&&video_phase){RECT d;int drawn=0;HDC gdc=NULL;int repaint=gpu_scene_dirty;if(gpu_video_begin_frame(repaint)){d=mysee_layout_cell(r,layout_id,0);drawn=gpu_video_draw_sample(video_sample,vw,vh,d);if(drawn&&(repaint||show_face_debug))gdc=gpu_video_get_dc();}if(drawn){if(video_frame_seq!=video_painted_seq){video_painted_seq=video_frame_seq;stats_present_count++;}if(gdc){if(repaint){paint_items(gdc,r,1);gpu_scene_dirty=0;}if(show_face_debug){draw_stats(gdc);gpu_stats_pending=0;}gpu_video_present();}else gpu_video_present();EndPaint(w,&ps);return;}release_video();if(!open_software_video(current_video_path)){video_phase=0;advance_slide();}gpu_scene_dirty=1;InvalidateRect(w,NULL,FALSE);EndPaint(w,&ps);return;}
#endif
    dc=CreateCompatibleDC(target);backbmp=CreateCompatibleBitmap(target,r.right-r.left,r.bottom-r.top);if(!dc||!backbmp){if(backbmp)DeleteObject(backbmp);if(dc)DeleteDC(dc);dc=target;}else{oldbmp=SelectObject(dc,backbmp);}if(video_frame_seq!=video_painted_seq&&video_phase){video_painted_seq=video_frame_seq;stats_present_count++;}paint_items(dc,r,0);draw_stats(dc);
    if(dc!=target){BitBlt(target,0,0,r.right-r.left,r.bottom-r.top,dc,0,0,SRCCOPY);SelectObject(dc,oldbmp);DeleteObject(backbmp);DeleteDC(dc);}EndPaint(w,&ps);
}
/* ===== 全屏控制、窗口消息与程序入口 ===== */
/* 中文说明：切换窗口和全屏显示状态。 */
static void set_fullscreen(int yes){fullscreen=yes;if(yes){SetWindowLongPtrW(hwnd,GWL_STYLE,WS_POPUP|WS_VISIBLE);SetWindowPos(hwnd,HWND_NOTOPMOST,0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN),SWP_FRAMECHANGED|SWP_SHOWWINDOW);}else{SetWindowLongPtrW(hwnd,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE);SetWindowPos(hwnd,HWND_NOTOPMOST,80,80,1024,720,SWP_FRAMECHANGED|SWP_SHOWWINDOW);}}
/* 中文说明：处理窗口消息、键鼠输入、定时器和绘制事件。 */
static LRESULT CALLBACK wndproc(HWND w,UINT m,WPARAM a,LPARAM b){switch(m){case WM_SIZE:gpu_scene_dirty=1;return 0;case WM_PAINT:paint(w);return 0;case WM_APP_PICTURES_READY:accept_photo_results();return 0;case WM_TIMER:reap_photo_threads();if(photo_load_pending){int started=start_photo_request();if(started==0&&slide_transition_pending)commit_slide_transition();}if(video_phase&&!video_frozen&&video_time_limit_reached(video_start_tick,GetTickCount())){hold_video_frame();if(!slide_transition_pending)advance_slide();}if(!video_phase&&!slide_transition_pending&&slide_timer_due(slide_seconds,GetTickCount64(),next_slide))advance_slide();if(video_phase&&!video_frozen&&GetTickCount64()>=video_due&&read_video())InvalidateRect(w,NULL,FALSE);if(show_face_debug&&GetTickCount64()-stats_tick>=1000){gpu_stats_pending=1;InvalidateRect(w,NULL,FALSE);}return 0;case WM_RBUTTONUP:show_context_menu(w,b);return 0;case WM_KEYDOWN:if(a==VK_ESCAPE){DestroyWindow(w);return 0;}if(a==VK_SPACE)toggle_video_mode();if(a==VK_UP)audio_adjust_volume(10);if(a==VK_DOWN)audio_adjust_volume(-10);if(slide_key_is_number((unsigned int)a))set_slide_interval(slide_seconds_from_key((unsigned int)a,slide_seconds));if(a==VK_RIGHT)advance_slide();if(a=='F')set_fullscreen(!fullscreen);if(a=='D'){show_face_debug=!show_face_debug;stats_tick=0;gpu_scene_dirty=1;gpu_stats_pending=1;}if(a=='Q')toggle_photo_order();if(a=='L'&&!(b&(1L<<30)))change_folder(w);InvalidateRect(w,NULL,FALSE);return 0;case WM_DESTROY:InterlockedExchange(&photo_shutting_down,1);KillTimer(w,TIMER_ID);release_video();
#ifndef MYSEE_NO_MF
gpu_video_shutdown();
#endif
free_pictures();PostQuitMessage(0);return 0;}return DefWindowProcW(w,m,a,b);}
/* 中文说明：初始化 COM、窗口和媒体状态并运行消息循环。 */
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,PWSTR cmd,int show){wchar_t dir[MAX_PATH],picked[MAX_PATH];WNDCLASSW wc;MSG msg;HRESULT hr;int com_started=0;(void)prev;(void)show;
#ifdef MYSEE_TRACE_FACE
if(cmd&&wcsncmp(cmd,L"--trace-face=",13)==0)return trace_face_command(cmd);
#endif
 #ifndef MYSEE_NO_MF
hr=CoInitializeEx(NULL,COINIT_MULTITHREADED);com_started=SUCCEEDED(hr);
 #endif
parse_folder_arg(dir,cmd);if(!dir[0])GetCurrentDirectoryW(MAX_PATH,dir);items=scan_folder(dir,&item_count,&photo_count,&video_count);if(!items){if(com_started)CoUninitialize();return 1;}if(photo_count==0&&choose_folder(NULL,dir,picked)){int total=0,photos=0,videos=0;Item*replacement=scan_folder(picked,&total,&photos,&videos);if(replacement&&total>0){free(items);items=replacement;item_count=total;photo_count=photos;video_count=videos;path_copy(dir,picked);}else{free(replacement);MessageBoxW(NULL,L"所选文件夹中没有可播放的 JPG、JPEG 或 MP4 文件。",L"MySee",MB_OK|MB_ICONINFORMATION);}}path_copy(active_folder,dir);mysee_photo_order_reset(photo_order,photo_count);if(!item_count){free(items);if(com_started)CoUninitialize();return 0;}ZeroMemory(&wc,sizeof(wc));wc.lpfnWndProc=wndproc;wc.hInstance=inst;wc.lpszClassName=L"MySeeFrame";wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);RegisterClassW(&wc);hwnd=CreateWindowExW(0,wc.lpszClassName,L"MySee",WS_POPUP|WS_VISIBLE,0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN),NULL,NULL,inst,NULL);if(!hwnd){free(items);if(com_started)CoUninitialize();return 1;}InitializeCriticalSection(&photo_result_lock);
#ifndef MYSEE_NO_MF
if(com_started){hr=MFStartup(MF_VERSION,MFSTARTUP_LITE);mf_started=SUCCEEDED(hr);if(mf_started)gpu_video_init(hwnd);}
#endif
load_pictures();next_slide=GetTickCount64()+(ULONGLONG)slide_seconds*1000;if(!photo_count&&video_count){video_phase=1;if(!open_video())video_phase=0;}SetTimer(hwnd,TIMER_ID,33,NULL);ShowWindow(hwnd,SW_SHOW);while(GetMessageW(&msg,NULL,0,0)>0){if(msg.message==WM_KEYDOWN&&msg.wParam==VK_NEXT){advance_slide();continue;}TranslateMessage(&msg);DispatchMessageW(&msg);}InterlockedExchange(&photo_shutting_down,1);wait_photo_threads();DeleteCriticalSection(&photo_result_lock);
#ifndef MYSEE_NO_MF
if(mf_started)MFShutdown();if(com_started)CoUninitialize();
#else
(void)hr;
#endif
free(items);return 0;}
