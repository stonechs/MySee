/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#include <stdio.h>
#include <stdint.h>
#include "photo_order.h"

/* 中文说明：验证随机序列包含全部唯一索引。 */
static int is_permutation(const int *order, int count) {
    unsigned char seen[32] = {0};
    int i;
    if (count > (int)sizeof(seen)) return 0;
    for (i = 0; i < count; ++i) {
        if (order[i] < 0 || order[i] >= count || seen[order[i]]) return 0;
        seen[order[i]] = 1;
    }
    return 1;
}

/* 中文说明：调用选图顺序逻辑并检查随机播放索引不重复且完整。 */
int main(void) {
    int order[16], copy[16], i;
    uint32_t seed_a = 0x12345678u, seed_b = 0x12345678u;
    mysee_photo_order_reset(order, 16);
    if (!is_permutation(order, 16)) { puts("FAIL sequential order"); return 1; }
    mysee_photo_order_shuffle(order, 16, &seed_a);
    mysee_photo_order_reset(copy, 16);
    mysee_photo_order_shuffle(copy, 16, &seed_b);
    if (!is_permutation(order, 16)) { puts("FAIL shuffled order is not a permutation"); return 1; }
    for (i = 0; i < 16; ++i) {
        if (order[i] != copy[i]) { puts("FAIL deterministic shuffle"); return 1; }
    }
    mysee_photo_order_reset(order, 1);
    mysee_photo_order_shuffle(order, 1, &seed_a);
    if (order[0] != 0) { puts("FAIL single-photo order"); return 1; }
    puts("PASS permutation, seeded shuffle, reset and single-photo order");
    return 0;
}
