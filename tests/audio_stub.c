/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#include "audio.h"
/* 中文说明：提供空的音频启动接口，供不测试音频的单元测试链接。 */
void audio_start(const wchar_t *path){(void)path;}
/* 中文说明：提供空的音频停止接口，供不测试音频的单元测试链接。 */
void audio_stop(void){}
/* 中文说明：提供空的音量控制接口，供不测试音频的单元测试链接。 */
void audio_adjust_volume(int delta){(void)delta;}
