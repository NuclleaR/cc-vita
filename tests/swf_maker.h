// Small movies made for tests, tag by tag.
#ifndef SWF_MAKER_H
#define SWF_MAKER_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <zlib.h>

#include "../src/swf.h"

typedef struct {
    uint8_t *p;
    size_t n, cap;
} Bytes;

static inline void put8(Bytes *b, unsigned v) {
    if (b->n == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 256;
        b->p = realloc(b->p, b->cap);
    }
    b->p[b->n++] = (uint8_t)v;
}
static inline void put16(Bytes *b, unsigned v) { put8(b, v); put8(b, v >> 8); }
static inline void put32(Bytes *b, uint32_t v) { put16(b, v); put16(b, v >> 16); }
static inline void put_bytes(Bytes *b, const void *d, size_t n) {
    for (size_t i = 0; i < n; i++) put8(b, ((const uint8_t *)d)[i]);
}
static inline void put_text(Bytes *b, const char *s) { put_bytes(b, s, strlen(s) + 1); }

// A tag of these contents (which are let go), at the end of out.
static inline void put_tag(Bytes *out, unsigned code, Bytes body) {
    put16(out, code << 6 | 0x3f);
    put32(out, (uint32_t)body.n);
    put_bytes(out, body.p, body.n);
    free(body.p);
}

static inline void show_frame(Bytes *out) { put16(out, 1 << 6); }

// Tag 148: a box (twips) and in it a picture of 2 x 2 points. In front of the picture's header
// are `before` bytes, as the game aligns them, and behind its points `after`; `missing` bytes
// of the points are not there.
typedef struct { int before, after, missing, alpha; } PictureOptions;
static inline void put_picture(Bytes *out, int id, const int box[4], PictureOptions o) {
    Bytes b = {0};
    put32(&b, id);
    put32(&b, box[0]); put32(&b, box[2]);   // xmin, xmax, ymin, ymax
    put32(&b, box[1]); put32(&b, box[3]);
    for (int i = 0; i < o.before; i++) put8(&b, 0);
    uint32_t words[24] = {0};
    const uint32_t size = 16 + o.after;
    memcpy(&words[0], "LXIP", 4);
    words[4] = words[5] = 2;
    words[6] = words[7] = 1;
    words[9] = sizeof words;
    words[12] = sizeof words + size;
    for (int i = 0; i < 24; i++) put32(&b, words[i]);
    for (uint32_t i = 0; i < size; i++) put8(&b, i >= 16 ? 0xee : i % 4 == 3 ? (unsigned)o.alpha : 100 + i);
    b.n -= o.missing;
    put_tag(out, 148, b);
}

// Tag 148 as the 2012 build has it: the box and pixels nobody can read.
static inline void put_box(Bytes *out, int id, const int box[4]) {
    Bytes b = {0};
    put32(&b, id);
    put32(&b, box[0]); put32(&b, box[2]);
    put32(&b, box[1]); put32(&b, box[3]);
    for (int i = 0; i < 200; i++) put8(&b, 0x55);
    put_tag(out, 148, b);
}

typedef struct { Bytes *to; unsigned byte; int n; } BitsOut;
static inline void bits(BitsOut *b, unsigned v, int n) {
    while (n--) {
        b->byte = b->byte << 1 | (v >> n & 1);
        if (++b->n == 8) { put8(b->to, b->byte); b->byte = b->n = 0; }
    }
}

// DefineBitsLossless: a picture of w x h points, all of this shade of grey.
static inline void put_bitmap(Bytes *out, int id, int w, int h, int grey) {
    uLong n = (uLong)w * h * 4;
    uLongf packed = compressBound(n);
    uint8_t *points = malloc(n), *z = malloc(packed);
    memset(points, grey, n);
    compress(z, &packed, points, n);
    Bytes b = {0};
    put16(&b, id);
    put8(&b, 5);   // 32 bits a point
    put16(&b, w); put16(&b, h);
    put_bytes(&b, z, packed);
    free(points);
    free(z);
    put_tag(out, 20, b);
}

// DefineShape: a square of 8 x 8 twips filled with a picture, a point to a twip.
static inline void put_filled_square(Bytes *out, int id, int bitmap) {
    Bytes t = {0};
    put16(&t, id);
    put8(&t, 0);                                                  // an empty box
    put8(&t, 1); put8(&t, 0x41); put16(&t, bitmap); put8(&t, 0);  // one fill, its matrix does nothing
    put8(&t, 0);                                                  // no lines
    BitsOut b = {&t, 0, 0};
    bits(&b, 1, 4); bits(&b, 0, 4);
    bits(&b, 0, 1); bits(&b, 4, 5); bits(&b, 1, 1);               // fill 1 from here on
    static const int step[4][2] = {{8, 0}, {0, 8}, {-8, 0}, {0, -8}};
    for (int i = 0; i < 4; i++) {
        bits(&b, 3, 2); bits(&b, 3, 4); bits(&b, 1, 1);           // a line, 5 bits each way
        bits(&b, (unsigned)step[i][0] & 31, 5); bits(&b, (unsigned)step[i][1] & 31, 5);
    }
    bits(&b, 0, 6);
    while (b.n) bits(&b, 0, 1);
    put_tag(out, 2, t);
}

// PlaceObject2: a character, its instance name (or NULL), the depth it masks up to (or 0).
static inline void put_place(Bytes *out, int depth, int id, const char *name, int covers) {
    Bytes b = {0};
    put8(&b, 0x02 | (name ? 0x20 : 0) | (covers ? 0x40 : 0));
    put16(&b, depth);
    put16(&b, id);
    if (name) put_text(&b, name);
    if (covers) put16(&b, covers);
    put_tag(out, 26, b);
}

// PlaceObject2 with a colour transform: times mul (256 is 1), plus add.
static inline void put_coloured(Bytes *out, int depth, int id, const int mul[4], const int add[4]) {
    Bytes b = {0};
    put8(&b, 0x02 | 0x08);
    put16(&b, depth);
    put16(&b, id);
    uint8_t bits[12] = {0};
    int at = 0;
    const int values[8] = {mul[0], mul[1], mul[2], mul[3], add[0], add[1], add[2], add[3]};
    const unsigned head = 1 << 5 | 1 << 4 | 10;   // it adds, it multiplies, 10 bits each
    for (int i = 5; i >= 0; i--, at++) bits[at / 8] |= (head >> i & 1) << (7 - at % 8);
    for (int v = 0; v < 8; v++)
        for (int i = 9; i >= 0; i--, at++) bits[at / 8] |= ((unsigned)values[v] >> i & 1) << (7 - at % 8);
    put_bytes(&b, bits, (at + 7) / 8);
    put_tag(out, 26, b);
}

// ---- scripts ----

static inline void push_text(Bytes *b, const char *s) {
    put8(b, 0x96);
    put16(b, (unsigned)strlen(s) + 2);
    put8(b, 0);
    put_text(b, s);
}
static inline void push_int(Bytes *b, int v) { put8(b, 0x96); put16(b, 5); put8(b, 7); put32(b, v); }
static inline void push_bool(Bytes *b, int v) { put8(b, 0x96); put16(b, 2); put8(b, 5); put8(b, v); }
enum { OP_GET_VARIABLE = 0x1c, OP_SET_VARIABLE = 0x1d, OP_CALL_FUNCTION = 0x3d };

// ---- the file ----

// The movie of these tags (which are let go); NULL if the engine doesn't read it.
static inline Movie *load_movie(Bytes tags) {
    Bytes f = {0};
    put_bytes(&f, "FWS\x08", 4);
    put32(&f, (uint32_t)(4 + 4 + 1 + 4 + tags.n + 2));
    put8(&f, 0);                        // an empty stage
    put16(&f, 30 << 8);                 // frames a second, 8.8
    put16(&f, 1);
    put_bytes(&f, tags.p, tags.n);
    put16(&f, 0);
    free(tags.p);
    char path[] = "/tmp/cc_swf_maker_XXXXXX", err[256] = "";
    int fd = mkstemp(path);
    Movie *m = NULL;
    if (fd >= 0 && write(fd, f.p, f.n) == (ssize_t)f.n) m = swf_load(path, err, sizeof err);
    if (fd >= 0) { close(fd); unlink(path); }
    if (!m) printf("      %s\n", err);
    free(f.p);
    return m;
}

#endif
