#ifndef MYSEE_SLIDE_CONTROL_H
#define MYSEE_SLIDE_CONTROL_H

static unsigned int slide_seconds_from_key(unsigned int key, unsigned int current)
{
    if (key >= '1' && key <= '9') return key - '0';
    if (key >= 0x61 && key <= 0x69) return key - 0x60;
    if (key == '0' || key == 0x60) return 10;
    return current;
}

static int slide_key_is_number(unsigned int key)
{
    return (key >= '0' && key <= '9') || (key >= 0x60 && key <= 0x69);
}

#endif
