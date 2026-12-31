#include "picture_size.h"

#include <math.h>
#include <stdlib.h>

#define SMALL_FOR 90    // draws: one that comes flying in has grown by then
#define COARSEST 0.65f  // of a picture's points on one of the screen's, after it was made smaller (0.5 on
                        // the 3DS, of 800 x 480); the skies are blurred clouds, 0.68 at 512 x 256

void (*picture_made_smaller)(Bitmap *bm);

uint8_t *picture_smaller(const uint8_t *rgba, int w, int h, int by_x, int by_y) {
    const int nw = (w + by_x - 1) / by_x, nh = (h + by_y - 1) / by_y;
    uint8_t *out = malloc((size_t)nw * nh * 4), *q = out;
    if (!out) return NULL;
    for (int y = 0; y < nh; y++)
        for (int x = 0; x < nw; x++, q += 4) {
            const int x0 = x * by_x, x1 = x0 + by_x < w ? x0 + by_x : w;
            const int y0 = y * by_y, y1 = y0 + by_y < h ? y0 + by_y : h;
            uint32_t r = 0, g = 0, b = 0, a = 0;
            const uint32_t n = (uint32_t)(x1 - x0) * (y1 - y0);
            for (int fy = y0; fy < y1; fy++) {
                const uint8_t *p = rgba + ((size_t)fy * w + x0) * 4;
                for (int fx = x0; fx < x1; fx++, p += 4) {
                    r += p[0] * p[3];
                    g += p[1] * p[3];
                    b += p[2] * p[3];
                    a += p[3];
                }
            }
            q[0] = a ? (r + a / 2) / a : 0;   // (what's clear has no colour to give)
            q[1] = a ? (g + a / 2) / a : 0;
            q[2] = a ? (b + a / 2) / a : 0;
            q[3] = (a + n / 2) / n;
        }
    return out;
}

// How many of the picture's points are on one of the screen's, along its width and its height.
// 0 if there's nothing to see of it.
static int how_fine(const DrawList *dl, const DrawItem *it, const Bitmap *bm, float *across, float *down) {
    if (it->mesh->nverts < 3) return 0;
    Vertex v[3];
    float uv[3][2];
    for (int i = 0; i < 3; i++) {
        v[i] = render_item_vertex(dl, it, i);
        render_item_uv(it, i, uv[i]);
    }
    const float x1 = v[1].x - v[0].x, y1 = v[1].y - v[0].y, x2 = v[2].x - v[0].x, y2 = v[2].y - v[0].y;
    const float u1 = uv[1][0] - uv[0][0], v1 = uv[1][1] - uv[0][1], u2 = uv[2][0] - uv[0][0], v2 = uv[2][1] - uv[0][1];
    const float d = u1 * v2 - u2 * v1;
    if (!(fabsf(d) > 1e-9f)) return 0;
    const float wide = hypotf(x1 * v2 - x2 * v1, y1 * v2 - y2 * v1) / fabsf(d);
    const float high = hypotf(x2 * u1 - x1 * u2, y2 * u1 - y1 * u2) / fabsf(d);
    if (!(wide > 0.5f && high > 0.5f)) return 0;
    *across = bm->w / wide;
    *down = bm->h / high;
    return 1;
}

// By how much a side can be divided: 1, 2, 4...
static int divisor(int side, float fine) {
    int by = 1;
    while (side / by >= SWF_BIG_PICTURE && fine / (by * 2) >= COARSEST) by *= 2;
    return by;
}

static void settle(Bitmap *bm) {
    bm->open = 0;
    if (!bm->tex) return;
    free(bm->rgba);
    bm->rgba = NULL;
}

void pictures_drawn(const DrawList *dl) {
    int made = 0;
    for (int i = 0; i < dl->n; i++) {
        const DrawItem *it = &dl->items[i];
        Bitmap *bm = it->bf ? it->bf->bitmap : NULL;
        float across, down;
        if (!bm || !bm->open || !bm->rgba || !how_fine(dl, it, bm, &across, &down)) continue;
        if (!bm->small || across < bm->fine[0]) bm->fine[0] = across;
        if (!bm->small || down < bm->fine[1]) bm->fine[1] = down;
        const int by_x = divisor(bm->w, bm->fine[0]), by_y = divisor(bm->h, bm->fine[1]);
        if (by_x == 1 && by_y == 1) { settle(bm); continue; }
        if (bm->small < SMALL_FOR) bm->small++;
        if (bm->small < SMALL_FOR || made) continue;
        uint8_t *rgba = picture_smaller(bm->rgba, bm->w, bm->h, by_x, by_y);
        if (!rgba) { settle(bm); continue; }
        free(bm->rgba);
        bm->rgba = rgba;
        bm->w = (bm->w + by_x - 1) / by_x;
        bm->h = (bm->h + by_y - 1) / by_y;
        bm->open = 0;
        made = 1;
        if (picture_made_smaller) picture_made_smaller(bm);
    }
}
