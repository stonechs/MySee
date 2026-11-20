#include <stdio.h>
#include "slide_control.h"
int main(void) {
    unsigned int key;
    for (key = '1'; key <= '9'; ++key) {
        unsigned int result = slide_seconds_from_key(key, 8);
        if (result != key - '0') { printf("FAIL key=%u got=%u\n", key, result); return 1; }
        if (slide_seconds_from_key(0x60 + key - '0', 8) != key - '0') { printf("FAIL numpad key=%u\n", key); return 1; }
    }
    if (slide_seconds_from_key('0', 8) != 10 || slide_seconds_from_key(0x60, 8) != 10 || slide_seconds_from_key('x', 7) != 7) {
        puts("FAIL zero or non-digit handling"); return 1;
    }
    puts("PASS main and numpad digits 1-9 map to seconds; 0 maps to 10; other keys preserve interval");
    return 0;
}
