#ifndef MYSEE_PHOTO_ORDER_H
#define MYSEE_PHOTO_ORDER_H

#include <stdint.h>

static uint32_t mysee_random_next(uint32_t *state) {
    uint32_t x = *state;
    if (x == 0) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void mysee_photo_order_reset(int *order, int count) {
    int i;
    for (i = 0; i < count; ++i) order[i] = i;
}

static void mysee_photo_order_shuffle(int *order, int count, uint32_t *state) {
    int i;
    for (i = count - 1; i > 0; --i) {
        int j = (int)(mysee_random_next(state) % (uint32_t)(i + 1));
        int temp = order[i];
        order[i] = order[j];
        order[j] = temp;
    }
}

#endif
