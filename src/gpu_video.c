/* 文件说明：Media Foundation 硬件解码帧与 D3D11 视频处理、显示路径。 */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mfobjects.h>
#include <mftransform.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "gpu_video.h"

static HWND g_hwnd;
static ID3D11Device *g_device;
static ID3D11DeviceContext *g_context;
static IDXGISwapChain *g_swap;
static IDXGISurface1 *g_surface;
static ID3D11RenderTargetView *g_rtv;
static IMFDXGIDeviceManager *g_manager;
static ID3D11VideoDevice *g_video_device;
static ID3D11VideoContext *g_video_context;
static ID3D11VideoProcessorEnumerator *g_enum;
static ID3D11VideoProcessor *g_processor;
static ID3D11VideoProcessorOutputView *g_output_view;
static int g_width, g_height, g_input_width, g_input_height;
static int g_dc_open;
static HRESULT g_last_hr=S_OK;
static int g_error_step;

/* 中文说明：释放 D3D11 视频处理器。 */
static void release_vp(void){if(g_output_view){ID3D11VideoProcessorOutputView_Release(g_output_view);g_output_view=NULL;}if(g_processor){ID3D11VideoProcessor_Release(g_processor);g_processor=NULL;}if(g_enum){ID3D11VideoProcessorEnumerator_Release(g_enum);g_enum=NULL;}g_input_width=g_input_height=0;}
/* 中文说明：释放视频交换链绘制目标和表面资源。 */
static void release_target(void){release_vp();if(g_rtv){ID3D11RenderTargetView_Release(g_rtv);g_rtv=NULL;}if(g_surface){IDXGISurface1_Release(g_surface);g_surface=NULL;}g_width=g_height=0;}

/* 中文说明：初始化 Media Foundation、D3D11 设备和视频呈现对象。 */
int gpu_video_init(HWND hwnd){DXGI_SWAP_CHAIN_DESC sd;D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0,D3D_FEATURE_LEVEL_9_3},got;IDXGIFactory*factory=NULL;UINT token=0;HRESULT hr;UINT flags=D3D11_CREATE_DEVICE_BGRA_SUPPORT|D3D11_CREATE_DEVICE_VIDEO_SUPPORT;g_hwnd=hwnd;hr=D3D11CreateDevice(NULL,D3D_DRIVER_TYPE_HARDWARE,NULL,flags,levels,sizeof(levels)/sizeof(levels[0]),D3D11_SDK_VERSION,&g_device,&got,&g_context);if(FAILED(hr))return 0;if(FAILED(ID3D11Device_QueryInterface(g_device,&IID_ID3D11VideoDevice,(void**)&g_video_device))||FAILED(ID3D11DeviceContext_QueryInterface(g_context,&IID_ID3D11VideoContext,(void**)&g_video_context)))goto fail;hr=MFCreateDXGIDeviceManager(&token,&g_manager);if(FAILED(hr)||FAILED(IMFDXGIDeviceManager_ResetDevice(g_manager,(IUnknown*)g_device,token)))goto fail;ZeroMemory(&sd,sizeof(sd));sd.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT|DXGI_USAGE_BACK_BUFFER;sd.BufferCount=1;sd.OutputWindow=hwnd;sd.Windowed=TRUE;sd.SwapEffect=DXGI_SWAP_EFFECT_SEQUENTIAL;sd.Flags=DXGI_SWAP_CHAIN_FLAG_GDI_COMPATIBLE;hr=CreateDXGIFactory(&IID_IDXGIFactory,(void**)&factory);if(SUCCEEDED(hr))hr=IDXGIFactory_CreateSwapChain(factory,(IUnknown*)g_device,&sd,&g_swap);if(factory)IDXGIFactory_Release(factory);if(FAILED(hr))goto fail;return 1;
fail:gpu_video_shutdown();return 0;}

/* 中文说明：释放 GPU 视频播放所用的 D3D11 和 Media Foundation 对象。 */
void gpu_video_shutdown(void){if(g_dc_open&&g_surface){IDXGISurface1_ReleaseDC(g_surface,NULL);g_dc_open=0;}release_target();if(g_swap){IDXGISwapChain_Release(g_swap);g_swap=NULL;}if(g_manager){IMFDXGIDeviceManager_Release(g_manager);g_manager=NULL;}if(g_video_context){ID3D11VideoContext_Release(g_video_context);g_video_context=NULL;}if(g_video_device){ID3D11VideoDevice_Release(g_video_device);g_video_device=NULL;}if(g_context){ID3D11DeviceContext_Release(g_context);g_context=NULL;}if(g_device){ID3D11Device_Release(g_device);g_device=NULL;}g_hwnd=NULL;}
/* 中文说明：检查 GPU 视频呈现设备是否已准备就绪。 */
int gpu_video_ready(void){return g_device&&g_swap&&g_manager;}

/* 中文说明：创建并配置支持硬件解码的 Media Foundation Source Reader。 */
int gpu_video_open_reader(const wchar_t*path,IMFSourceReader**out,int*width,int*height){IMFAttributes*a=NULL;IMFMediaType*t=NULL;IMFSourceReader*r=NULL;HRESULT hr;UINT64 z=0;if(!gpu_video_ready()||!path||!out)return 0;*out=NULL;hr=MFCreateAttributes(&a,4);if(SUCCEEDED(hr))hr=IMFAttributes_SetUnknown(a,&MF_SOURCE_READER_D3D_MANAGER,(IUnknown*)g_manager);if(SUCCEEDED(hr))hr=IMFAttributes_SetUINT32(a,&MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS,TRUE);if(SUCCEEDED(hr))hr=IMFAttributes_SetUINT32(a,&MF_SOURCE_READER_DISABLE_DXVA,FALSE);if(SUCCEEDED(hr))hr=MFCreateSourceReaderFromURL(path,a,&r);if(a)IMFAttributes_Release(a);if(FAILED(hr))goto fail;IMFSourceReader_SetStreamSelection(r,MF_SOURCE_READER_ALL_STREAMS,FALSE);hr=IMFSourceReader_SetStreamSelection(r,MF_SOURCE_READER_FIRST_VIDEO_STREAM,TRUE);if(FAILED(hr))goto fail;hr=MFCreateMediaType(&t);if(SUCCEEDED(hr))hr=IMFMediaType_SetGUID(t,&MF_MT_MAJOR_TYPE,&MFMediaType_Video);if(SUCCEEDED(hr))hr=IMFMediaType_SetGUID(t,&MF_MT_SUBTYPE,&MFVideoFormat_NV12);if(SUCCEEDED(hr))hr=IMFSourceReader_SetCurrentMediaType(r,MF_SOURCE_READER_FIRST_VIDEO_STREAM,NULL,t);if(t){IMFMediaType_Release(t);t=NULL;}if(FAILED(hr))goto fail;hr=IMFSourceReader_GetCurrentMediaType(r,MF_SOURCE_READER_FIRST_VIDEO_STREAM,&t);if(SUCCEEDED(hr))hr=IMFMediaType_GetUINT64(t,&MF_MT_FRAME_SIZE,&z);if(t)IMFMediaType_Release(t);if(FAILED(hr)||!(int)(z>>32)||!(int)z)goto fail;if(width)*width=(int)(z>>32);if(height)*height=(int)z;*out=r;return 1;
fail:if(t)IMFMediaType_Release(t);if(r)IMFSourceReader_Release(r);return 0;}

/* 中文说明：检查 Source Reader 是否启用了硬件变换器。 */
int gpu_video_reader_hardware_mft_marked(IMFSourceReader*reader){IMFSourceReaderEx*ex=NULL;IMFTransform*mft=NULL;IMFAttributes*attrs=NULL;GUID category;LPWSTR url=NULL;UINT32 len=0;int yes=0;if(!reader||FAILED(IMFSourceReader_QueryInterface(reader,&IID_IMFSourceReaderEx,(void**)&ex)))return 0;if(SUCCEEDED(IMFSourceReaderEx_GetTransformForStream(ex,MF_SOURCE_READER_FIRST_VIDEO_STREAM,0,&category,&mft))&&mft&&SUCCEEDED(IMFTransform_GetAttributes(mft,&attrs))&&attrs&&SUCCEEDED(IMFAttributes_GetAllocatedString(attrs,&MFT_ENUM_HARDWARE_URL_Attribute,&url,&len)))yes=1;if(url)CoTaskMemFree(url);if(attrs)IMFAttributes_Release(attrs);if(mft)IMFTransform_Release(mft);IMFSourceReaderEx_Release(ex);return yes;}

/* 中文说明：按窗口尺寸创建或更新 D3D11 交换链目标。 */
static int ensure_target(void){RECT r;ID3D11Texture2D*back=NULL;HRESULT hr;int w,h,had_target;if(!g_swap)return 0;GetClientRect(g_hwnd,&r);w=r.right-r.left;h=r.bottom-r.top;if(w<1||h<1)return 0;if(w==g_width&&h==g_height&&g_rtv&&g_surface)return 1;if(g_dc_open&&g_surface){IDXGISurface1_ReleaseDC(g_surface,NULL);g_dc_open=0;}had_target=g_width>0&&g_height>0;release_target();if(had_target){hr=IDXGISwapChain_ResizeBuffers(g_swap,1,(UINT)w,(UINT)h,DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_SWAP_CHAIN_FLAG_GDI_COMPATIBLE);if(FAILED(hr))return 0;}hr=IDXGISwapChain_GetBuffer(g_swap,0,&IID_ID3D11Texture2D,(void**)&back);if(SUCCEEDED(hr))hr=ID3D11Device_CreateRenderTargetView(g_device,(ID3D11Resource*)back,NULL,&g_rtv);if(SUCCEEDED(hr))hr=IDXGISwapChain_GetBuffer(g_swap,0,&IID_IDXGISurface1,(void**)&g_surface);if(back)ID3D11Texture2D_Release(back);if(FAILED(hr)){release_target();return 0;}g_width=w;g_height=h;return 1;}

/* 中文说明：准备当前视频帧的输出目标。 */
int gpu_video_begin_frame(int clear_background){float black[4]={0,0,0,1};if(!ensure_target())return 0;ID3D11DeviceContext_OMSetRenderTargets(g_context,1,&g_rtv,NULL);if(clear_background)ID3D11DeviceContext_ClearRenderTargetView(g_context,g_rtv,black);return 1;}

/* 中文说明：创建与视频输入输出尺寸匹配的视频处理器。 */
static int ensure_processor(int iw,int ih){D3D11_VIDEO_PROCESSOR_CONTENT_DESC d;D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ov;ID3D11Texture2D*back=NULL;HRESULT hr;if(iw==g_input_width&&ih==g_input_height&&g_processor&&g_output_view)return 1;release_vp();ZeroMemory(&d,sizeof(d));d.InputFrameFormat=D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;d.InputFrameRate.Numerator=30;d.InputFrameRate.Denominator=1;d.InputWidth=(UINT)iw;d.InputHeight=(UINT)ih;d.OutputFrameRate.Numerator=30;d.OutputFrameRate.Denominator=1;d.OutputWidth=(UINT)g_width;d.OutputHeight=(UINT)g_height;d.Usage=D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;g_error_step=20;hr=ID3D11VideoDevice_CreateVideoProcessorEnumerator(g_video_device,&d,&g_enum);if(SUCCEEDED(hr)){g_error_step=21;hr=ID3D11VideoDevice_CreateVideoProcessor(g_video_device,g_enum,0,&g_processor);}if(SUCCEEDED(hr)){g_error_step=22;hr=IDXGISwapChain_GetBuffer(g_swap,0,&IID_ID3D11Texture2D,(void**)&back);}ZeroMemory(&ov,sizeof(ov));ov.ViewDimension=D3D11_VPOV_DIMENSION_TEXTURE2D;ov.Texture2D.MipSlice=0;if(SUCCEEDED(hr)){g_error_step=23;hr=ID3D11VideoDevice_CreateVideoProcessorOutputView(g_video_device,(ID3D11Resource*)back,g_enum,&ov,&g_output_view);}if(back)ID3D11Texture2D_Release(back);g_last_hr=hr;if(FAILED(hr)){release_vp();return 0;}g_input_width=iw;g_input_height=ih;return 1;}

/* 中文说明：用 D3D11 视频处理器裁剪并缩放解码样本。 */
int gpu_video_draw_sample(IMFSample*sample,int width,int height,RECT dst){IMFMediaBuffer*b=NULL;IMFDXGIBuffer*dx=NULL;ID3D11Texture2D*texture=NULL;ID3D11VideoProcessorInputView*iv=NULL;D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC id;D3D11_VIDEO_PROCESSOR_STREAM stream;UINT sub=0;RECT src;HRESULT hr;int dw=dst.right-dst.left,dh=dst.bottom-dst.top;if(!sample||width<=0||height<=0||dw<=0||dh<=0||!ensure_target()||!ensure_processor(width,height))return 0;g_error_step=30;hr=IMFSample_GetBufferByIndex(sample,0,&b);if(SUCCEEDED(hr)){g_error_step=31;hr=IMFMediaBuffer_QueryInterface(b,&IID_IMFDXGIBuffer,(void**)&dx);}if(SUCCEEDED(hr)){g_error_step=32;hr=IMFDXGIBuffer_GetResource(dx,&IID_ID3D11Texture2D,(void**)&texture);}if(SUCCEEDED(hr)){g_error_step=33;hr=IMFDXGIBuffer_GetSubresourceIndex(dx,&sub);}ZeroMemory(&id,sizeof(id));id.ViewDimension=D3D11_VPIV_DIMENSION_TEXTURE2D;id.Texture2D.MipSlice=0;id.Texture2D.ArraySlice=sub;if(SUCCEEDED(hr)){g_error_step=34;hr=ID3D11VideoDevice_CreateVideoProcessorInputView(g_video_device,(ID3D11Resource*)texture,g_enum,&id,&iv);}if(SUCCEEDED(hr)){src.left=0;src.top=0;src.right=width;src.bottom=height;if((int64_t)width*dh>(int64_t)height*dw){int nw=(int)((int64_t)height*dw/dh);src.left=(width-nw)/2;src.right=src.left+nw;}else{int nh=(int)((int64_t)width*dh/dw);src.top=(height-nh)/2;src.bottom=src.top+nh;}ID3D11VideoContext_VideoProcessorSetOutputTargetRect(g_video_context,g_processor,TRUE,&dst);ID3D11VideoContext_VideoProcessorSetStreamFrameFormat(g_video_context,g_processor,0,D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);ID3D11VideoContext_VideoProcessorSetStreamSourceRect(g_video_context,g_processor,0,TRUE,&src);ID3D11VideoContext_VideoProcessorSetStreamDestRect(g_video_context,g_processor,0,TRUE,&dst);ZeroMemory(&stream,sizeof(stream));stream.Enable=TRUE;stream.pInputSurface=iv;g_error_step=35;hr=ID3D11VideoContext_VideoProcessorBlt(g_video_context,g_processor,g_output_view,0,1,&stream);}g_last_hr=hr;if(iv)ID3D11VideoProcessorInputView_Release(iv);if(texture)ID3D11Texture2D_Release(texture);if(dx)IMFDXGIBuffer_Release(dx);if(b)IMFMediaBuffer_Release(b);return SUCCEEDED(hr);}
/* 中文说明：返回最近一次 GPU 视频操作的 HRESULT。 */
HRESULT gpu_video_last_error(void){return g_last_hr;}
/* 中文说明：返回最近一次 GPU 操作的失败步骤编号。 */
int gpu_video_error_step(void){return g_error_step;}

/* 中文说明：获取交换链表面的 GDI 设备上下文用于调试叠加。 */
HDC gpu_video_get_dc(void){HDC dc=NULL;if(!ensure_target()||!g_surface||g_dc_open)return NULL;if(SUCCEEDED(IDXGISurface1_GetDC(g_surface,FALSE,&dc)))g_dc_open=1;return dc;}
/* 中文说明：释放 GDI 表面并提交交换链帧。 */
void gpu_video_present(void){if(g_dc_open&&g_surface){IDXGISurface1_ReleaseDC(g_surface,NULL);g_dc_open=0;}if(g_swap)IDXGISwapChain_Present(g_swap,1,0);}
