/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#include <stdio.h>
#include "layouts.h"

/* 中文说明：验证竖条布局的格子数量和排列。 */
static int check_vertical_layout(int layout, int expected_slots)
{
    static const int widths[] = {799, 1023, 1365, 1920, 1921};
    RECT bounds = {17, 23, 0, 777};
    int w, i;
    if (mysee_layout_slots(layout) != expected_slots) return 0;
    for (w = 0; w < (int)(sizeof(widths) / sizeof(widths[0])); ++w) {
        int previous_right;
        bounds.right = bounds.left + widths[w];
        previous_right = bounds.left;
        for (i = 0; i < expected_slots; ++i) {
            RECT cell = mysee_layout_cell(bounds, layout, i);
            if (cell.left != previous_right || cell.top != bounds.top ||
                cell.bottom != bounds.bottom || cell.right <= cell.left) return 0;
            previous_right = cell.right;
        }
        if (previous_right != bounds.right) return 0;
    }
    return 1;
}

/* 中文说明：逐一验证布局定义中的格子坐标和尺寸。 */
int main(void)
{
    int layout, i;
    RECT bounds = {0, 0, 1920, 1080};
    if (MYSEE_LAYOUT_COUNT != 7 || MYSEE_LAYOUT_MAX_CELLS != 5) return 1;
    if (!check_vertical_layout(5, 3) || !check_vertical_layout(6, 5)) return 2;
    for (layout = 0; layout < MYSEE_LAYOUT_COUNT; ++layout) {
        int slots = mysee_layout_slots(layout);
        if (slots < 1 || slots > MYSEE_LAYOUT_MAX_CELLS) return 3;
        for (i = 0; i < slots; ++i) {
            RECT cell = mysee_layout_cell(bounds, layout, i);
            if (cell.left < bounds.left || cell.top < bounds.top ||
                cell.right > bounds.right || cell.bottom > bounds.bottom ||
                cell.right <= cell.left || cell.bottom <= cell.top) return 4;
        }
    }
    puts("PASS seven layouts; 3-column and 5-column cells tile window widths without gaps");
    return 0;
}
