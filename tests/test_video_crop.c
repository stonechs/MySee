/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#include <stdio.h>
#include "video_crop.h"

/* 中文说明：验证不同视频宽高比在布局中的裁剪跳过边界。 */
int main(void)
{
    if (video_crop_keep_permille(1920, 1080, 1920, 1080) != 1000 ||
        video_crop_too_severe(1920, 1080, 1920, 1080)) {
        puts("FAIL matching aspect ratio"); return 1;
    }
    if (video_crop_keep_permille(1920, 1080, 960, 1080) != 500 ||
        !video_crop_too_severe(1920, 1080, 960, 1080)) {
        puts("FAIL split portrait cell must skip wide video"); return 2;
    }
    if (video_crop_keep_permille(1440, 1080, 1920, 1080) != 750 ||
        video_crop_too_severe(1440, 1080, 1920, 1080)) {
        puts("FAIL moderate crop remains playable"); return 3;
    }
    if (video_crop_keep_permille(1500, 1000, 900, 1000) != 600 ||
        video_crop_too_severe(1500, 1000, 900, 1000)) {
        puts("FAIL 60 percent threshold boundary"); return 4;
    }
    if (!video_crop_too_severe(1080, 1920, 1920, 1080)) {
        puts("FAIL portrait video in wide cell"); return 5;
    }
    if (!video_crop_too_severe(0, 1080, 1920, 1080)) {
        puts("FAIL invalid dimensions"); return 6;
    }
    puts("PASS video crop retention threshold (60 percent)");
    return 0;
}
