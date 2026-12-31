// Big pictures drawn much finer than the screen shows them are made smaller, as in the 3DS port.
// The sky of 26 levels is 1024 x 1024 points, squeezed so that the GPU reads almost three rows of it
// for each one on the screen. On a Vita levels 7 and 11 took it 38 ms a picture, 16 without pictures.
//
// How fine a picture is drawn is only known when it's drawn: the files have it at its own size, and
// the levels scale it.
#ifndef CC_PICTURE_SIZE_H
#define CC_PICTURE_SIZE_H

#include <stdint.h>

#include "render.h"
#include "swf.h"

// After a list was drawn. A picture that was drawn too fine 90 times on end is made smaller, once; one
// drawn any larger than that stays as it is. At most one a call: it takes some milliseconds.
void pictures_drawn(const DrawList *dl);

// Called with the picture whose rgba, w and h are the smaller ones from now on, so that the platform
// makes its texture again.
extern void (*picture_made_smaller)(Bitmap *bm);

// The picture with 1/by_x of the points across and 1/by_y down, each the mean of those it stands for
// (malloc'd; NULL without memory).
uint8_t *picture_smaller(const uint8_t *rgba, int w, int h, int by_x, int by_y);

#endif
