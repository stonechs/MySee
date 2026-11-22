/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#include "viewer.h"

/* 中文说明：提供空图像加载接口，供不测试图像解码的测试链接。 */
int image_load(const wchar_t *path, Picture *out) {
    (void)path;
    (void)out;
    return 0;
}

/* 中文说明：提供空图像释放接口，供不测试图像解码的测试链接。 */
void image_free(Picture *picture) {
    (void)picture;
}
