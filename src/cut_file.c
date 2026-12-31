// The file: a Header, an Entry for each different outline (in the order of their keys), then their
// code. A fill's code: the corners that are no point of its outline (where sides cross), as x,y
// floats, then for every corner of every triangle the step from the corner before it, as a zigzag
// number in groups of 7 bits, low first. Most steps take one byte.
#include "cut_file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char magic[4];
    uint32_t entries, code_bytes;   // code_bytes is a multiple of 4
    uint32_t zero;
    uint64_t sum;                   // of all that follows
} Header;

typedef struct {
    uint64_t key;                   // of the outline
    uint32_t at, len;               // its code
    uint32_t ntris, nextra;
} Entry;

_Static_assert(sizeof(Header) == 24 && sizeof(Entry) == 24, "the file's layout");

static const char MAGIC[4] = {'C', 'C', 'T', '1'};   // another number when the cutter changes

struct CutFile {
    Entry *entries;
    uint32_t nentries, entries_cap;
    uint8_t *code;
    uint32_t code_bytes, code_cap;
    uint8_t *file;                  // cut_read: entries and code are in here
    int found, missing;
};

static uint64_t mix(uint64_t h, const void *p, size_t words) {
    const uint8_t *b = p;
    for (size_t i = 0; i < words; i++, b += 4) {
        uint32_t w;
        memcpy(&w, b, 4);
        h = (h ^ w) * 0x100000001b3ull;
        h ^= h >> 32;
    }
    return h;
}

static uint64_t key_of(const ShapeFill *sf) {
    uint64_t h = mix(0xcbf29ce484222325ull, &sf->npoints, 1);
    h = mix(h, sf->loop_start, sf->nloops + 1);
    return mix(h, sf->pts, (size_t)sf->npoints * 2);
}

CutFile *cut_new(void) { return calloc(1, sizeof(CutFile)); }

int cut_is_new(const CutFile *c) { return !c->file; }

void cut_free(CutFile *c) {
    if (!c) return;
    if (c->file) {
        free(c->file);
    } else {
        free(c->entries);
        free(c->code);
    }
    free(c);
}

void cut_counts(const CutFile *c, int *found, int *missing) {
    *found = c->found;
    *missing = c->missing;
}

// ---- reading ----

CutFile *cut_read(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    setvbuf(f, NULL, _IONBF, 0);   // straight into our memory, in one piece
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = size >= (long)sizeof(Header) ? malloc(size) : NULL;
    int whole = d && fread(d, 1, size, f) == (size_t)size;
    fclose(f);
    Header h;
    if (whole) memcpy(&h, d, sizeof h);
    if (!whole || memcmp(h.magic, MAGIC, 4) || h.zero || h.code_bytes % 4 ||
        sizeof h + (uint64_t)h.entries * sizeof(Entry) + h.code_bytes != (uint64_t)size ||
        mix(0, d + sizeof h, (size - sizeof h) / 4) != h.sum) {
        free(d);
        return NULL;
    }
    CutFile *c = cut_new();
    if (!c) { free(d); return NULL; }
    c->file = d;
    c->entries = (Entry *)(d + sizeof h);
    c->nentries = h.entries;
    c->code = d + sizeof h + (size_t)h.entries * sizeof(Entry);
    c->code_bytes = h.code_bytes;
    return c;
}

static const Entry *entry_of(const CutFile *c, uint64_t key) {
    uint32_t lo = 0, hi = c->nentries;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (c->entries[mid].key < key) lo = mid + 1;
        else hi = mid;
    }
    return lo < c->nentries && c->entries[lo].key == key ? &c->entries[lo] : NULL;
}

// Fails on code no cut_add has made.
static int decode(const CutFile *c, const Entry *e, const ShapeFill *sf, float *out) {
    const uint8_t *extra = c->code + e->at, *p = extra + (size_t)e->nextra * 8, *end = extra + e->len;
    const uint32_t npoints = sf->npoints, all = npoints + e->nextra;
    uint32_t at = 0;
    for (uint32_t k = e->ntris * 3; k; k--, out += 2) {
        uint32_t v = 0, b;
        int shift = 0;
        do {
            if (p == end || shift > 28) return 0;
            b = *p++;
            v |= (b & 127) << shift;
            shift += 7;
        } while (b & 128);
        at += (v >> 1) ^ -(v & 1);
        if (at >= all) return 0;
        if (at < npoints) memcpy(out, sf->pts + at * 2, 8);
        else memcpy(out, extra + (size_t)(at - npoints) * 8, 8);
    }
    return 1;
}

int cut_find(CutFile *c, const ShapeFill *sf, float **tris, int *cap) {
    const Entry *e = entry_of(c, key_of(sf));
    // (a corner takes a byte at least: that keeps ntris to what the file can hold)
    if (e && (uint64_t)e->at + e->len <= c->code_bytes && (uint64_t)e->nextra * 8 + (uint64_t)e->ntris * 3 <= e->len) {
        int need = (int)e->ntris * 6;
        if (need > *cap) {
            float *more = realloc(*tris, sizeof(float) * need);
            if (more) { *tris = more; *cap = need; }
        }
        if (need <= *cap && decode(c, e, sf, *tris)) {
            c->found++;
            return (int)e->ntris;
        }
    }
    c->missing++;
    return -1;
}

// ---- making (on the PC) ----

static void code_put(CutFile *c, const void *p, uint32_t n) {
    if (c->code_bytes + n > c->code_cap) {
        c->code_cap = (c->code_bytes + n) * 2;
        c->code = realloc(c->code, c->code_cap);
    }
    memcpy(c->code + c->code_bytes, p, n);
    c->code_bytes += n;
}

typedef struct { uint64_t place; uint32_t n; } Point;

static uint64_t place_of(const float *xy) {
    uint64_t v;
    memcpy(&v, xy, 8);
    return v;
}

static int by_place(const void *a, const void *b) {
    const Point *p = a, *q = b;
    if (p->place != q->place) return p->place < q->place ? -1 : 1;
    return p->n < q->n ? -1 : p->n > q->n;
}

void cut_add(CutFile *c, const ShapeFill *sf, const float *tris, int ntris) {
    Entry e = {.key = key_of(sf), .at = c->code_bytes, .ntris = ntris};
    for (uint32_t i = 0; i < c->nentries; i++)
        if (c->entries[i].key == e.key) return;   // the same outline again
    const uint32_t npoints = sf->npoints;
    Point *points = malloc(sizeof(Point) * (npoints + 1));
    for (uint32_t i = 0; i < npoints; i++) points[i] = (Point){place_of(sf->pts + i * 2), i};
    qsort(points, npoints, sizeof *points, by_place);

    uint32_t *corner = malloc(sizeof(uint32_t) * (ntris * 3 + 1));
    for (int k = 0; k < ntris * 3; k++) {
        const uint64_t place = place_of(tris + k * 2);
        uint32_t lo = 0, hi = npoints;
        while (lo < hi) {
            uint32_t mid = (lo + hi) / 2;
            if (points[mid].place < place) lo = mid + 1;
            else hi = mid;
        }
        if (lo < npoints && points[lo].place == place) { corner[k] = points[lo].n; continue; }
        uint32_t x = 0;   // no point of the outline
        while (x < e.nextra && memcmp(c->code + e.at + x * 8, &place, 8)) x++;
        if (x == e.nextra) { code_put(c, &place, 8); e.nextra++; }
        corner[k] = npoints + x;
    }
    uint32_t before = 0;
    for (int k = 0; k < ntris * 3; k++) {
        const int32_t step = (int32_t)(corner[k] - before);
        before = corner[k];
        uint32_t v = ((uint32_t)step << 1) ^ (uint32_t)(step >> 31);
        uint8_t b[5];
        int n = 0;
        for (; v > 127; v >>= 7) b[n++] = (uint8_t)(v | 128);
        b[n++] = (uint8_t)v;
        code_put(c, b, n);
    }
    free(corner);
    free(points);
    e.len = c->code_bytes - e.at;
    if (c->nentries == c->entries_cap) {
        c->entries_cap = c->entries_cap ? c->entries_cap * 2 : 256;
        c->entries = realloc(c->entries, sizeof(Entry) * c->entries_cap);
    }
    c->entries[c->nentries++] = e;
}

static int by_key(const void *a, const void *b) {
    const Entry *p = a, *q = b;
    return p->key < q->key ? -1 : p->key > q->key;
}

int cut_write(CutFile *c, const char *path) {
    while (c->code_bytes % 4) code_put(c, "", 1);
    if (c->nentries) qsort(c->entries, c->nentries, sizeof(Entry), by_key);
    Header h = {.entries = c->nentries, .code_bytes = c->code_bytes};
    memcpy(h.magic, MAGIC, 4);
    h.sum = mix(mix(0, c->entries, c->nentries * sizeof(Entry) / 4), c->code, c->code_bytes / 4);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(c->entries, sizeof(Entry), c->nentries, f) == c->nentries &&
             fwrite(c->code, 1, c->code_bytes, f) == c->code_bytes;
    ok &= fclose(f) == 0;
    if (!ok) remove(path);
    return ok;
}
