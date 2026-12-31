#include "hostfont.h"
#include "render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *read_file(const char *path, size_t *len) {
    FILE *f = path ? fopen(path, "rb") : NULL;
    *len = 0;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 0 ? malloc(n) : NULL;
    if (d && fread(d, 1, n, f) != (size_t)n) { free(d); d = NULL; }
    fclose(f);
    *len = d ? (size_t)n : 0;
    return d;
}

static int rd16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static unsigned ru16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t ru32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// A letter before it is on the atlas.
typedef struct {
    HostGlyph g;
    unsigned x, y, w, h;       // its picture: on the font's page
    const uint8_t *ink;        // or here, a byte for each pixel (ours)
    float scale;               // font pixels to a pixel of the picture
    int mirrored;
} Letter;

static int by_code(const void *a, const void *b) {
    unsigned x = ((const Letter *)a)->g.code, y = ((const Letter *)b)->g.code;
    return x < y ? -1 : x > y;
}

const HostGlyph *hostfont_glyph(const HostFont *hf, unsigned code) {
    int lo = 0, hi = hf->nglyphs - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (hf->glyphs[mid].code == code) return &hf->glyphs[mid];
        if (hf->glyphs[mid].code < code) lo = mid + 1;
        else hi = mid - 1;
    }
    return NULL;
}

// What the texts use of the thousands of letters in the game's font: Latin-1, dashes, quotes and
// the ellipsis, arrows.
static int wanted(unsigned code) {
    return code < 0x100 || (code >= 0x2010 && code < 0x2028) || (code >= 0x2190 && code < 0x2194);
}

#define MAX_LETTERS (0x100 + 24 + 4)
#define OURS_SIZE 60           // the font our letters are drawn for (older copies have it at 20)

// Our letters (tools/draw_letters.py, pack) after the n read from the game's; how many there are then.
static int add_ours(Letter *all, int n, int cap, int size, const uint8_t *d, size_t len) {
    enum { HEAD = 8, ENTRY = 20 };
    if (!d || len < HEAD || memcmp(d, "CCL1", 4)) return n;
    const uint32_t count = ru32(d + 4);
    if (count > (len - HEAD) / ENTRY) return n;
    const uint8_t *ink = d + HEAD + count * ENTRY, *end = d + len;
    const float scale = size / (float)OURS_SIZE;
    const int games = n;
    for (uint32_t i = 0; i < count && n < cap; i++) {
        const uint8_t *e = d + HEAD + i * ENTRY;
        const unsigned base = ru32(e + 4), w = ru16(e + 14), h = ru16(e + 16);
        const int step = rd16(e + 12);
        Letter l = {.scale = scale};
        if (base) {   // the game's own letter, maybe the other way round
            const Letter *of = NULL;
            for (int k = 0; k < games && !of; k++)
                if (all[k].g.code == base) of = &all[k];
            if (!of) continue;
            l = *of;
            l.mirrored = ru16(e + 18) != 0;
            if (l.mirrored) l.g.xoff = of->g.advance - of->g.xoff - (int)of->w;
        } else {
            if ((size_t)(end - ink) < (size_t)w * h) break;
            l.w = w;
            l.h = h;
            l.ink = ink;
            l.g.xoff = rd16(e + 8);
            l.g.yoff = rd16(e + 10);
            ink += (size_t)w * h;
        }
        if (step) l.g.advance = (int16_t)lroundf(step * scale);
        l.g.code = ru32(e);
        all[n++] = l;
    }
    return n;
}

HostFont *hostfont_load(const char *fnt_path, const char *dds_path, const char *letters_path, char *err, int errlen) {
    size_t flen, dlen, olen;
    uint8_t *fnt = read_file(fnt_path, &flen);
    if (!fnt || flen < 4 || memcmp(fnt, "BMF\3", 4)) {
        snprintf(err, errlen, "can't read the font %s", fnt_path);
        free(fnt);
        return NULL;
    }
    uint8_t *ours = read_file(letters_path, &olen);
    HostFont *hf = calloc(1, sizeof(HostFont));
    const int cap = MAX_LETTERS + (ours && olen >= 8 ? (int)(olen / 20) : 0);
    Letter *all = calloc(cap, sizeof *all);
    int n = 0;
    // blocks: type, size, body (1 info, 2 common, 3 pages, 4 chars, 5 kerning)
    for (size_t p = 4; p + 5 <= flen;) {
        int type = fnt[p];
        uint32_t size = ru32(fnt + p + 1);
        const uint8_t *b = fnt + p + 5;
        if (size > flen - p - 5) break;
        if (type == 1 && size >= 2) {
            int s = rd16(b);
            hf->size = s < 0 ? -s : s;
        } else if (type == 2 && size >= 4) {
            hf->line_height = ru16(b);
            hf->base = ru16(b + 2);
        } else if (type == 4) {
            for (uint32_t i = 0; i + 20 <= size && n < MAX_LETTERS; i += 20) {
                const uint8_t *c = b + i;
                if (!wanted(ru32(c)) || c[18] != 0) continue;   // (the first page has all of those)
                Letter *l = &all[n++];
                l->g.code = ru32(c);
                l->x = ru16(c + 4);
                l->y = ru16(c + 6);
                l->w = ru16(c + 8);
                l->h = ru16(c + 10);
                l->g.xoff = rd16(c + 12);
                l->g.yoff = rd16(c + 14);
                l->g.advance = rd16(c + 16);
                l->scale = 1;
            }
        }
        p += 5 + size;
    }
    free(fnt);
    if (!hf->size) hf->size = hf->line_height ? hf->line_height : 20;
    n = add_ours(all, n, cap, hf->size, ours, olen);
    qsort(all, n, sizeof *all, by_code);

    uint8_t *dds = read_file(dds_path, &dlen);
    const char *why = NULL;
    unsigned dh = 0, dw = 0;
    if (!dds || dlen < 128 || memcmp(dds, "DDS ", 4) || ru32(dds + 88) != 32) {
        why = "can't read the font page (32-bit DDS expected)";
    } else {
        dh = ru32(dds + 12);
        dw = ru32(dds + 16);
        if ((uint64_t)dw * dh * 4 + 128 > dlen) why = "font page too short:";
    }
    if (why) {
        snprintf(err, errlen, "%s %s", why, dds_path);
        free(dds);
        free(ours);
        free(all);
        free(hf);
        return NULL;
    }
    // channel masks tell where R, G, B, A sit in each 32-bit pixel
    uint32_t mask[4] = {ru32(dds + 92), ru32(dds + 96), ru32(dds + 100), ru32(dds + 104)};
    int shift[4];
    for (int k = 0; k < 4; k++) {
        shift[k] = 0;
        while (mask[k] && !(mask[k] >> shift[k] & 1)) shift[k]++;
    }
    const uint8_t *px = dds + 128;

    // shelf-pack the pictures into a 1024-wide atlas with a pixel of space around each (a letter
    // that looks like another one has its place)
    const unsigned AW = 1024;
    typedef struct { unsigned x, y; } Spot;
    unsigned x = 1, y = 1, row_h = 0;
    Spot *at = calloc(n + 1, sizeof *at);
    for (int c = 0; c < n; c++) {
        const Letter *l = &all[c];
        if (!l->w || !l->h) continue;
        int k = 0;
        while (k < c && !(all[k].w == l->w && all[k].h == l->h && all[k].x == l->x && all[k].y == l->y && all[k].ink == l->ink)) k++;
        if (k < c) { at[c] = at[k]; continue; }
        if (x + l->w + 1 > AW) { x = 1; y += row_h + 1; row_h = 0; }
        at[c] = (Spot){x, y};
        x += l->w + 1;
        if (l->h > row_h) row_h = l->h;
    }
    unsigned AH = 1;
    while (AH < y + row_h + 1) AH *= 2;
    Bitmap *a = &hf->atlas;
    a->w = AW;
    a->h = AH;
    a->rgba = calloc((size_t)AW * AH, 4);
    hf->nglyphs = n;
    hf->glyphs = calloc(n + 1, sizeof *hf->glyphs);
    for (int c = 0; c < n; c++) {
        const Letter *l = &all[c];
        HostGlyph *g = &hf->glyphs[c];
        *g = l->g;
        if (!l->w || !l->h) continue;
        uint8_t ink = 0;
        for (unsigned j = 0; j < l->h; j++)
            for (unsigned i = 0; i < l->w; i++) {
                uint8_t *o = a->rgba + ((size_t)(at[c].y + j) * AW + at[c].x + i) * 4;
                if (l->ink) {
                    o[0] = o[1] = o[2] = 255;
                    o[3] = l->ink[(size_t)j * l->w + i];
                } else if (l->x + i < dw && l->y + j < dh) {
                    uint32_t v = ru32(px + ((size_t)(l->y + j) * dw + l->x + i) * 4);
                    for (int k = 0; k < 4; k++) o[k] = mask[k] ? (v & mask[k]) >> shift[k] : 255;
                }
                ink |= o[3];
            }
        if (!ink) continue;   // (the file has a box for a space, too)
        // the glyph quad, in font pixels from the top-left of the line
        const float s = l->scale;
        float x0 = g->xoff * s, y0 = g->yoff * s, x1 = x0 + l->w * s, y1 = y0 + l->h * s;
        float u0 = (float)at[c].x / AW, v0 = (float)at[c].y / AH, u1 = (float)(at[c].x + l->w) / AW, v1 = (float)(at[c].y + l->h) / AH;
        if (l->mirrored) { float t = u0; u0 = u1; u1 = t; }
        float xy[12] = {x0, y0, x1, y0, x1, y1, x0, y0, x1, y1, x0, y1};
        float uv[12] = {u0, v0, u1, v0, u1, v1, u0, v0, u1, v1, u0, v1};
        Mesh *m = &g->box.mesh;
        m->nverts = 6;
        m->xy = malloc(sizeof xy);
        m->uv = malloc(sizeof uv);
        memcpy(m->xy, xy, sizeof xy);
        memcpy(m->uv, uv, sizeof uv);
        m->bounds[0] = x0; m->bounds[1] = y0; m->bounds[2] = x1; m->bounds[3] = y1;
        g->box.bitmap = a;
        g->box.clip = 1;
        g->box.smooth = 1;
    }
    free(at);
    free(all);
    free(ours);
    free(dds);
    return hf;
}

int hostfont_upload(HostFont *hf, void *(*alloc)(size_t bytes, void *ctx), void *ctx) {
    size_t n = 0;
    for (int c = 0; c < hf->nglyphs; c++) n += hf->glyphs[c].box.mesh.nverts;
    TexVertex *v = n ? alloc(n * sizeof *v, ctx) : NULL;
    if (!v) return 0;
    for (int c = 0; c < hf->nglyphs; c++) {
        Mesh *m = &hf->glyphs[c].box.mesh;
        if (!m->nverts) continue;
        for (int i = 0; i < m->nverts; i++)
            v[i] = (TexVertex){m->xy[i * 2], m->xy[i * 2 + 1], 0.5f, m->uv[i * 2], m->uv[i * 2 + 1]};
        m->gpu = v;
        v += m->nverts;
    }
    return 1;
}
