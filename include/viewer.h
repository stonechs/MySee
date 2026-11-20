#ifndef MYSEE_VIEWER_H
#define MYSEE_VIEWER_H
#include <windows.h>
#include <stdint.h>
#define MYSEE_MAX_FACES 16
#define MYSEE_FACE_CROP_MARGIN 16
typedef struct { int w,h; unsigned char *bgra; RECT face; RECT faces[MYSEE_MAX_FACES]; int face_count; int has_face; } Picture;
int image_load(const wchar_t *path, Picture *out);
void image_free(Picture *p);
int face_detect(const Picture *p, RECT *face_box, RECT *faces, int max_faces);
void face_layout_crop(int image_w, int image_h, const RECT *faces, int face_count, int target_w, int target_h, RECT *crop);
#endif
