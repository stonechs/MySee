#ifndef MYSEE_VIEWER_H
#define MYSEE_VIEWER_H
#include <windows.h>
#include <stdint.h>
typedef struct { int w,h; unsigned char *bgra; RECT face; int has_face; } Picture;
int image_load(const wchar_t *path, Picture *out);
void image_free(Picture *p);
int face_detect(const Picture *p, RECT *face_box);
void face_layout_crop(int image_w, int image_h, RECT face_box, int target_w, int target_h, RECT *crop);
#endif
