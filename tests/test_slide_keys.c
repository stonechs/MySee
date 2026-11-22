/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#include <stdio.h>
#include "slide_control.h"
/* 中文说明：验证数字键轮播间隔和零值停止定时的规则。 */
int main(void) {
    unsigned int key;
    for (key = '1'; key <= '9'; ++key) {
        unsigned int result = slide_seconds_from_key(key, 5);
        unsigned int pad = 0x60 + key - '0';
        if (result != key - '0' || slide_seconds_from_key(pad, 5) != key - '0') {
            printf("FAIL digit mapping key=%u\n", key); return 1;
        }
    }
    if (slide_seconds_from_key('0', 5) != 0 || slide_seconds_from_key(0x60, 5) != 0 ||
        slide_seconds_from_key('x', 7) != 7) { puts("FAIL stop or invalid key"); return 1; }
    if (slide_timer_due(0, 10000, 1) || !slide_timer_due(5, 5000, 5000) ||
        slide_timer_due(5, 4999, 5000)) { puts("FAIL slideshow timer"); return 1; }
    if (video_time_limit_reached(1000, 30999) || !video_time_limit_reached(1000, 31000) ||
        video_time_limit_reached(0, 999999)) { puts("FAIL video 30 second limit"); return 1; }
    puts("PASS number keys, stop mode, 5-second timer and 30-second video limit");
    return 0;
}
