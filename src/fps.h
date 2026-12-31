// The small frames-a-second counter: pictures shown over the last second. Platform-free: the app
// tells it the time at every picture and draws the number.
#ifndef CC_FPS_H
#define CC_FPS_H

#include <stdint.h>

typedef struct {
    uint64_t since;   // when this second began (microseconds), 0 before the first picture
    int pictures;     // shown in it so far
    int number;       // the last whole second's, + 1 (0: none yet)
} FpsCount;

// One more picture at that time (microseconds, never 0): the number to show, -1 before there is one.
int fps_count(FpsCount *f, uint64_t now);

#endif
