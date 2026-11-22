/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { BYTE b, g, r, a; } Pixel;

static const Pixel top_down_rows[4] = {
    {  0,   0, 255, 0}, /* top: red */
    {  0, 255,   0, 0}, /* green */
    {255,   0,   0, 0}, /* blue */
    {  0, 255, 255, 0}  /* bottom: yellow */
};

/* 中文说明：把探针采样颜色转换为可读名称。 */
static const char *color_name(Pixel p) {
    if (p.r == 255 && p.g == 0   && p.b == 0)   return "RED";
    if (p.r == 0   && p.g == 255 && p.b == 0)   return "GREEN";
    if (p.r == 0   && p.g == 0   && p.b == 255) return "BLUE";
    if (p.r == 255 && p.g == 255 && p.b == 0)   return "YELLOW";
    return "UNKNOWN";
}

/* 中文说明：创建彩色行 DIB 并检查非零源 Y 坐标的实际绘制结果。 */
int main(void) {
    Pixel top_down[16], bottom_up[16];
    BITMAPINFO dst_info;
    HDC dc = NULL;
    HBITMAP dst = NULL, old = NULL;
    void *dst_bits = NULL;
    int i, ok = 1;

    /* The positive-height DIB's memory rows
       are bottom-to-top; the negative-height DIB's are top-to-bottom. */
    for (i = 0; i < 4; ++i) {
        int x;
        for (x = 0; x < 4; ++x) {
            top_down[i * 4 + x] = top_down_rows[i];
            bottom_up[i * 4 + x] = top_down_rows[3 - i];
        }
    }

    ZeroMemory(&dst_info, sizeof(dst_info));
    dst_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    dst_info.bmiHeader.biWidth = 4;
    dst_info.bmiHeader.biHeight = -4;
    dst_info.bmiHeader.biPlanes = 1;
    dst_info.bmiHeader.biBitCount = 32;
    dst_info.bmiHeader.biCompression = BI_RGB;
    dc = CreateCompatibleDC(NULL);
    if (!dc) { fprintf(stderr, "CreateCompatibleDC failed\n"); return 2; }
    dst = CreateDIBSection(dc, &dst_info, DIB_RGB_COLORS, &dst_bits, NULL, 0);
    if (!dst || !dst_bits) { fprintf(stderr, "CreateDIBSection failed\n"); DeleteDC(dc); return 2; }
    old = (HBITMAP)SelectObject(dc, dst);

    printf("StretchDIBits DIB orientation and cropped-source probe.\n");
    for (i = 0; i < 2; ++i) {
        const Pixel *source = i == 0 ? top_down : bottom_up;
        int bi_height = i == 0 ? -4 : 4;
        const char *kind = i == 0 ? "top-down" : "bottom-up";
        printf("biHeight=%d (%s), source bytes in memory: ", bi_height, kind);
        for (int j = 0; j < 4; ++j) printf("%s%s", j ? "," : "", color_name(source[j * 4]));
        printf("\n");

        {
            static const char *expected[4] = {"RED", "GREEN", "BLUE", "YELLOW"};
            BITMAPINFO src_info;
            int copied;
            ZeroMemory(&src_info, sizeof(src_info));
            src_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            src_info.bmiHeader.biWidth = 4;
            src_info.bmiHeader.biHeight = bi_height;
            src_info.bmiHeader.biPlanes = 1;
            src_info.bmiHeader.biBitCount = 32;
            src_info.bmiHeader.biCompression = BI_RGB;
            copied = StretchDIBits(dc, 0, 0, 4, 4, 0, 0, 4, 4, source,
                                   &src_info, DIB_RGB_COLORS, SRCCOPY);
            GdiFlush();
            if (copied <= 0) { fprintf(stderr, "full-image copy failed (%d)\n", copied); ok = 0; }
            printf("  full-image output rows:");
            for (int row = 0; row < 4; ++row) {
                Pixel p = ((const Pixel *)dst_bits)[row * 4];
                printf(" %s", color_name(p));
                if (strcmp(color_name(p), expected[row]) != 0) ok = 0;
            }
            printf("\n");
        }

    }

    /* On the MySee-style top-down source compare a top-half crop [0,2)
       using the documented top-origin ySrc and the height-bottom formula. */
    {
        BITMAPINFO src_info;
        int ys[2] = {0, 4 - 2};
        static const char *expected[2][4] = {
            {"BLUE", "BLUE", "YELLOW", "YELLOW"},
            {"RED", "RED", "GREEN", "GREEN"}
        };
        printf("top-down crop [top=0,bottom=2): literal ySrc=0 vs height-bottom ySrc=2\n");
        ZeroMemory(&src_info, sizeof(src_info));
        src_info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        src_info.bmiHeader.biWidth = 4;
        src_info.bmiHeader.biHeight = -4;
        src_info.bmiHeader.biPlanes = 1;
        src_info.bmiHeader.biBitCount = 32;
        src_info.bmiHeader.biCompression = BI_RGB;
        for (i = 0; i < 2; ++i) {
            Pixel *out = (Pixel *)dst_bits;
            int row;
            for (row = 0; row < 16; ++row) out[row] = (Pixel){0,0,0,0};
            GdiFlush();
            int copied = StretchDIBits(dc, 0, 0, 4, 4, 0, ys[i], 4, 2,
                                       top_down, &src_info,
                                       DIB_RGB_COLORS, SRCCOPY);
            if (copied == 0 || copied == (int)GDI_ERROR) { ok = 0; continue; }
            GdiFlush();
            printf("  ySrc=%d ret=%d -> output rows", ys[i], copied);
            for (row = 0; row < 4; ++row) {
                const char *actual = color_name(((const Pixel *)dst_bits)[row * 4]);
                printf(" %s", actual);
                if (strcmp(actual, expected[i][row]) != 0) ok = 0;
            }
            printf("\n");
        }
    }

    SelectObject(dc, old);
    DeleteObject(dst);
    DeleteDC(dc);
    if (!ok) fprintf(stderr, "Observed StretchDIBits behavior differs from expected Windows compatibility behavior.\n");
    return ok ? 0 : 1;
}
