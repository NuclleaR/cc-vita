// Big pictures that are always drawn much finer than the screen are made smaller, once, and the others
// stay as they are.
//
// picture_size_test [GAME_DIR]    (without it only what needs no game files)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/picture_size.h"
#include "swf_maker.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

// ---- the points ----

static void the_points(void) {
    // 4 x 2, a row of red and a row of blue; the last point is clear, and green
    const uint8_t p[4 * 2 * 4] = {200, 0, 0, 255, 100, 0, 0, 255, 50, 0, 0, 255, 50, 0, 0, 255,
                                  0, 0, 200, 255, 0, 0, 100, 255, 0, 0, 50, 255, 0, 255, 0, 0};
    uint8_t *q = picture_smaller(p, 4, 2, 2, 1);
    check("half as wide: each point the mean of two", q && q[0] == 150 && q[4] == 50 && q[8 + 2] == 150 && q[3] == 255);
    check("what is clear lends it no colour", q && q[12 + 1] == 0 && q[12 + 2] == 50 && q[12 + 3] == 128);
    free(q);
    q = picture_smaller(p, 4, 2, 1, 2);
    check("half as high", q && q[0] == 100 && q[2] == 100 && q[3] == 255);
    free(q);
    q = picture_smaller(p, 4, 2, 4, 2);
    check("a quarter as wide and half as high: one point", q && q[0] == 57 && q[2] == 50 && q[3] == 223);
    free(q);
    const uint8_t odd[3 * 4] = {10, 0, 0, 255, 20, 0, 0, 255, 90, 0, 0, 255};
    q = picture_smaller(odd, 3, 1, 2, 1);
    check("an odd one out stays itself", q && q[0] == 15 && q[4] == 90);
    free(q);
}

// ---- when ----

static int g_told;
static Bitmap *g_which;
static void made_smaller(Bitmap *bm) { g_told++; g_which = bm; }

typedef struct { Bitmap bm; BitmapFill bf; float xy[12], uv[12]; DrawItem it; } Drawn;

// A picture of w x h points, in a box of 1000 x 1000, drawn with so many of its points on one of the screen's
static void picture_of(Drawn *d, int w, int h, float across, float down) {
    static const float corner[12] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    memset(d, 0, sizeof *d);
    d->bm = (Bitmap){.w = w, .h = h, .rgba = calloc((size_t)w * h, 4), .open = 1};
    for (int i = 0; i < 12; i++) d->uv[i] = corner[i], d->xy[i] = corner[i] * 1000;
    d->bf.bitmap = &d->bm;
    d->bf.mesh = (Mesh){.nverts = 6, .xy = d->xy, .uv = d->uv, .bounds = {0, 0, 1000, 1000}};
    d->it = (DrawItem){.mesh = &d->bf.mesh, .bf = &d->bf, .m = {w / across / 1000, 0, 0, h / down / 1000, 0, 0}};
}

static void draw(DrawItem *items, int n, int times) {
    const DrawList dl = {.items = items, .n = n};
    for (int i = 0; i < times; i++) pictures_drawn(&dl);
}

static int is(const Drawn *d, int w, int h) { return d->bm.w == w && d->bm.h == h; }

static void when(void) {
    Drawn d;
    picture_made_smaller = made_smaller;

    picture_of(&d, 1024, 1024, 1.359f, 2.718f);   // the sky of levels 7 and 11, as the Vita's log has it
    g_told = 0;
    draw(&d.it, 1, 89);
    check("not at once: it may be flying in", is(&d, 1024, 1024) && !g_told);
    draw(&d.it, 1, 1);
    check("the sky: 1024 x 1024 to 512 x 256, as on the 3DS", is(&d, 512, 256));
    check("the platform is told, once", g_told == 1 && g_which == &d.bm);
    draw(&d.it, 1, 300);
    check("and that is its size", is(&d, 512, 256) && g_told == 1);
    free(d.bm.rgba);

    picture_of(&d, 356, 356, 1, 1);
    draw(&d.it, 1, 300);
    check("a picture as fine as the screen stays", is(&d, 356, 356));
    free(d.bm.rgba);

    picture_of(&d, 1024, 512, 1.25f, 1.25f);
    draw(&d.it, 1, 300);
    check("so does one that would be too coarse at half its size", is(&d, 1024, 512));
    free(d.bm.rgba);

    picture_of(&d, 64, 64, 8, 8);
    d.bm.open = 0;   // (as swf.c has it)
    draw(&d.it, 1, 300);
    check("and a small one", is(&d, 64, 64));
    free(d.bm.rgba);

    picture_of(&d, 512, 512, 2, 2);
    const Mat m = d.it.m;
    const float c = cosf(0.7f), s = sinf(0.7f);
    d.it.m = (Mat){m.a * c, m.a * s, -m.d * s, m.d * c, 300, 100};
    draw(&d.it, 1, 90);
    check("turned, it is as fine", is(&d, 256, 256));
    free(d.bm.rgba);

    picture_of(&d, 512, 512, 4, 4);
    draw(&d.it, 1, 50);
    d.it.m = (Mat){1.024f, 0, 0, 1.024f, 0, 0};   // 512 points on 1024 of the screen's
    draw(&d.it, 1, 1);
    d.it.m = (Mat){0.128f, 0, 0, 0.128f, 0, 0};
    draw(&d.it, 1, 300);
    check("drawn large once, it stays large", is(&d, 512, 512));
    free(d.bm.rgba);

    picture_of(&d, 512, 512, 4, 4);
    draw(&d.it, 1, 50);
    d.it.m = (Mat){512 / 2.f / 1000, 0, 0, 512 / 2.f / 1000, 0, 0};
    draw(&d.it, 1, 1);
    d.it.m = (Mat){0.128f, 0, 0, 0.128f, 0, 0};
    draw(&d.it, 1, 39);
    check("its largest time is what counts", is(&d, 256, 256));
    free(d.bm.rgba);

    picture_of(&d, 512, 512, 4, 4);
    d.it.m = (Mat){0};
    draw(&d.it, 1, 300);
    check("shrunk to nothing it says nothing", is(&d, 512, 512) && d.bm.open);
    free(d.bm.rgba);

    static Drawn two[2];
    DrawItem items[2];
    for (int i = 0; i < 2; i++) { picture_of(&two[i], 256, 256, 2, 2); items[i] = two[i].it; }
    g_told = 0;
    draw(items, 2, 90);
    check("one at a time", g_told == 1);
    draw(items, 2, 1);
    check("then the next", g_told == 2 && is(&two[0], 128, 128) && is(&two[1], 128, 128));
    for (int i = 0; i < 2; i++) free(two[i].bm.rgba);

    int texture;   // the platform has its copy: ours goes when nothing more is to be made of it
    picture_of(&d, 356, 356, 1, 1);
    d.bm.tex = &texture;
    draw(&d.it, 1, 1);
    check("its points are let go as soon as it is to stay", !d.bm.rgba && !d.bm.open);
    picture_made_smaller = NULL;
}

// ---- from a file ----

static void from_a_file(void) {
    Bytes f = {0};
    put_bitmap(&f, 1, 128, 128, 90);
    put_filled_square(&f, 2, 1);
    put_bitmap(&f, 3, 128, 127, 90);
    put_filled_square(&f, 4, 3);
    show_frame(&f);
    Movie *m = load_movie(f);
    const Bitmap *big = m ? m->chars[1].ptr : NULL, *small = m ? m->chars[3].ptr : NULL;
    check("a picture of 128 points a side or more is looked at", big && big->open);
    check("a smaller one isn't", small && !small->open);
    if (m) swf_free(m);
}

static void the_skies(const char *dir) {
    static const char *const files[] = {"sky1.swf", "sky2.swf", "sky3.swf"};
    int open = 0;
    for (int i = 0; i < 3; i++) {
        char path[1024], err[256];
        snprintf(path, sizeof path, "%s/game/%s", dir, files[i]);
        Movie *m = swf_load(path, err, sizeof err);
        for (int id = 0; m && id < 65536; id++) {
            const Shape *s = m->chars[id].type == CHAR_SHAPE ? m->chars[id].ptr : NULL;
            if (s && s->picture && s->picture->w > 1000 && s->picture->open) { open++; break; }
        }
        if (m) swf_free(m);
    }
    check("the game's skies are looked at", open == 3);
}

int main(int argc, char **argv) {
    the_points();
    when();
    from_a_file();
    if (argc > 1) the_skies(argv[1]);
    if (g_failed) printf("%d failed\n", g_failed);
    else printf("all good\n");
    return g_failed != 0;
}
