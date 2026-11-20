#ifndef MYSEE_LAYOUTS_H
#define MYSEE_LAYOUTS_H

#include <stdint.h>
#include "viewer.h"

#define MYSEE_LAYOUT_COUNT 7
#define MYSEE_LAYOUT_MAX_CELLS 5

static const int mysee_layouts[MYSEE_LAYOUT_COUNT][MYSEE_LAYOUT_MAX_CELLS][4] = {
    {{0,0,1000,1000}},
    {{0,0,500,1000},{500,0,500,1000}},
    {{0,0,500,500},{500,0,500,500},{0,500,500,500},{500,500,500,500}},
    {{0,0,660,1000},{660,0,340,500},{660,500,340,500}},
    {{0,0,620,1000},{620,0,380,330},{620,330,380,340},{620,670,380,330}},
    {{0,0,333,1000},{333,0,334,1000},{667,0,333,1000}},
    {{0,0,200,1000},{200,0,200,1000},{400,0,200,1000},{600,0,200,1000},{800,0,200,1000}}
};

static int mysee_layout_slots(int layout)
{
    return layout == 0 ? 1 : layout == 1 ? 2 :
        layout == 2 || layout == 4 ? 4 : layout == 6 ? 5 : 3;
}

static RECT mysee_layout_cell(RECT bounds, int layout, int cell)
{
    int64_t width = bounds.right - bounds.left;
    int64_t height = bounds.bottom - bounds.top;
    const int *spec = mysee_layouts[layout][cell];
    RECT out;
    out.left = bounds.left + (int)(width * spec[0] / 1000);
    out.top = bounds.top + (int)(height * spec[1] / 1000);
    out.right = bounds.left + (int)(width * (spec[0] + spec[2]) / 1000);
    out.bottom = bounds.top + (int)(height * (spec[1] + spec[3]) / 1000);
    return out;
}

#endif
