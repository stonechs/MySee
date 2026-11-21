#ifndef MYSEE_VIDEO_CROP_H
#define MYSEE_VIDEO_CROP_H

#include <stdint.h>

#define MYSEE_VIDEO_MIN_RETAIN_PERMILLE 600

/* Fraction of the source frame that remains when center-cropped to a cell. */
static int video_crop_keep_permille(int video_w, int video_h, int cell_w, int cell_h)
{
    int64_t source_cross, cell_cross;
    if (video_w <= 0 || video_h <= 0 || cell_w <= 0 || cell_h <= 0) return 0;
    source_cross = (int64_t)video_w * cell_h;
    cell_cross = (int64_t)video_h * cell_w;
    if (source_cross >= cell_cross)
        return (int)(cell_cross * 1000 / source_cross);
    return (int)(source_cross * 1000 / cell_cross);
}

static int video_crop_too_severe(int video_w, int video_h, int cell_w, int cell_h)
{
    return video_crop_keep_permille(video_w, video_h, cell_w, cell_h) <
        MYSEE_VIDEO_MIN_RETAIN_PERMILLE;
}

#endif
