#include "fps.h"

#define SECOND 1000000

int fps_count(FpsCount *f, uint64_t now) {
    if (!f->since) {
        f->since = now;   // the first picture starts the second, it isn't one of it
        return -1;
    }
    f->pictures++;
    uint64_t passed = now - f->since;
    if (passed >= SECOND) {
        f->number = (int)(((uint64_t)f->pictures * SECOND + passed / 2) / passed) + 1;
        f->pictures = 0;
        f->since = now;
    }
    return f->number - 1;
}
