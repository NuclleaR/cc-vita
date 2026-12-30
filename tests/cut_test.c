// Fills cut into triangles ahead of time, on the PC (cut_file.h): what is drawn must not change by a
// bit, and a file that is damaged, or made for something else, must do no harm.
//
// cut_test [folder with the game's game/ and levels/]
#include <dirent.h>
#include <strings.h>
#include <sys/wait.h>

#include "../src/cc_host.h"
#include "../src/cut_file.h"
#include "../src/render.h"
#include "swf_maker.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

// ---- a movie with one shape ----

static void add_fill(Shape *s, FillStyle style, const float *pts, const int *loops, int nloops) {
    s->fills = realloc(s->fills, sizeof(ShapeFill) * (s->nfills + 1));
    ShapeFill *f = &s->fills[s->nfills++];
    memset(f, 0, sizeof *f);
    f->style = style;
    f->nloops = nloops;
    f->npoints = loops[nloops];
    f->loop_start = malloc(sizeof(int) * (nloops + 1));
    memcpy(f->loop_start, loops, sizeof(int) * (nloops + 1));
    f->pts = malloc(sizeof(float) * 2 * f->npoints);
    memcpy(f->pts, pts, sizeof(float) * 2 * f->npoints);
}

// A star whose sides cross (corners that are in no outline), a square with a hole, a gradient,
// and an outline of nothing. shift moves the star's first point.
static Movie *shapes(float shift) {
    Bytes t = {0};
    show_frame(&t);
    Movie *m = load_movie(t);
    Shape *s = calloc(1, sizeof *s);
    const float star[] = {shift, -1000.25f, 588, 809, -951, -309, 951, -309, -588, 809};
    const float hole[] = {0, 0, 900, 0, 900, 900, 0, 900, 300, 300, 600.5f, 300, 600, 600.125f, 300, 600};
    add_fill(s, (FillStyle){.color = {255, 0, 0, 255}}, star, (int[]){0, 5}, 1);
    add_fill(s, (FillStyle){.color = {0, 90, 0, 128}}, hole, (int[]){0, 4, 8}, 2);
    add_fill(s, (FillStyle){.type = FILL_LINEAR, .gmat = {0.05f, 0, 0, 0.05f, 450, 450}, .nstops = 2, .ratio = {0, 255},
                            .stop = {{0, 0, 0, 255}, {255, 255, 255, 255}}}, hole, (int[]){0, 4}, 1);
    add_fill(s, (FillStyle){.color = {1, 2, 3, 4}}, star, (int[]){0, 2}, 1);
    m->chars[5].type = CHAR_SHAPE;
    m->chars[5].ptr = s;
    return m;
}

static int same_mesh(const Mesh *a, const Mesh *b) {
    const size_t n = a->nverts;
    return a->nverts == b->nverts && !memcmp(a->bounds, b->bounds, sizeof a->bounds) &&
           (!n || (!memcmp(a->xy, b->xy, n * 8) && !a->rgba == !b->rgba && (!a->rgba || !memcmp(a->rgba, b->rgba, n * 4)) &&
                   !a->uv == !b->uv && (!a->uv || !memcmp(a->uv, b->uv, n * 8))));
}

static int same_shape(const Shape *a, const Shape *b) {
    int same = a->nbfills == b->nbfills && same_mesh(&a->mesh, &b->mesh);
    for (int i = 0; same && i < a->nbfills; i++) same = same_mesh(&a->bfills[i].mesh, &b->bfills[i].mesh);
    return same;
}

static int same_movie(const Movie *a, const Movie *b) {
    for (int i = 0; i < 65536; i++) {
        if (a->chars[i].type != b->chars[i].type) return 0;
        if (a->chars[i].type == CHAR_SHAPE && !same_shape(a->chars[i].ptr, b->chars[i].ptr)) return 0;
        if (a->chars[i].type != CHAR_FONT) continue;
        const Font *f = a->chars[i].ptr, *g = b->chars[i].ptr;
        for (int k = 0; k < f->nglyphs; k++)
            if (f->glyphs[k] && !same_shape(f->glyphs[k], g->glyphs[k])) return 0;
    }
    return 1;
}

// ---- files ----

static char g_path[64];

static long file_size(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n;
}

static void write_file(const uint8_t *p, size_t n) {
    FILE *f = fopen(g_path, "wb");
    fwrite(p, 1, n, f);
    fclose(f);
}

// Cuts the movie, which is let go, into g_path.
static int cut_to_file(Movie *m) {
    CutFile *c = cut_new();
    render_tessellate_cut(m, c);
    int ok = cut_write(c, g_path);
    cut_free(c);
    swf_free(m);
    return ok;
}

static void made_shapes(void) {
    Movie *plain = shapes(0);
    render_tessellate_all(plain);
    check("the shapes have triangles", ((Shape *)plain->chars[5].ptr)->mesh.nverts > 60);
    check("a file is written", cut_to_file(shapes(0)));

    CutFile *c = cut_read(g_path);
    check("and read", c != NULL);
    if (!c) { swf_free(plain); return; }
    int found, missing;
    Movie *m = shapes(0);
    render_tessellate_cut(m, c);
    cut_counts(c, &found, &missing);
    check("every fill is found in it", found == 4 && missing == 0);
    check("the triangles are the same to the bit", same_movie(plain, m));
    swf_free(m);

    Movie *other = shapes(1), *other_plain = shapes(1);
    render_tessellate_all(other_plain);
    render_tessellate_cut(other, c);
    cut_counts(c, &found, &missing);
    check("an outline that has changed is cut here", missing == 2 && same_movie(other_plain, other));
    swf_free(other);
    swf_free(other_plain);
    cut_free(c);

    m = shapes(0);
    render_tessellate_cut(m, NULL);
    check("without a file they are cut here", same_movie(plain, m));
    swf_free(m);

    // every byte of the file damaged in turn, and the file cut short at every place
    static uint8_t bytes[1 << 16];
    FILE *f = fopen(g_path, "rb");
    const long n = f ? (long)fread(bytes, 1, sizeof bytes, f) : 0;
    if (f) fclose(f);
    const int whole = n > 0 && n == file_size(g_path);
    int harmless = whole;
    for (long i = 0; harmless && i < n; i++) {
        bytes[i] ^= 0x41;
        write_file(bytes, n);
        bytes[i] ^= 0x41;
        c = cut_read(g_path);
        if (!c) continue;
        m = shapes(0);
        render_tessellate_cut(m, c);
        harmless = same_movie(plain, m);
        swf_free(m);
        cut_free(c);
    }
    check("a damaged file does no harm, whichever byte it is", harmless);
    int refused = whole;
    for (long i = 0; refused && i < n; i++) {
        write_file(bytes, i);
        c = cut_read(g_path);
        refused = !c;
        cut_free(c);
    }
    check("a file that is cut short is not used", refused);
    unlink(g_path);
    check("nor one that is not there", cut_read(g_path) == NULL);
    swf_free(plain);
}

// ---- outlines are the same on the PC and the Vita ----

// Whose qsort leaves things that compare the same in which order is up to each library: here in
// the order they came, or, with g_ties_backwards, the other way round.
static int g_ties_backwards;

static void merge_sort(char *v, char *spare, size_t n, size_t size, int (*cmp)(const void *, const void *)) {
    if (n < 2) return;
    const size_t half = n / 2;
    merge_sort(v, spare, half, size, cmp);
    merge_sort(v + half * size, spare, n - half, size, cmp);
    size_t a = 0, b = half;
    for (size_t k = 0; k < n; k++) {
        int second = a == half;
        if (!second && b < n) {
            const int c = cmp(v + a * size, v + b * size);
            second = c > 0 || (c == 0 && g_ties_backwards);
        }
        memcpy(spare + k * size, v + (second ? b++ : a++) * size, size);
    }
    memcpy(v, spare, n * size);
}

void qsort(void *v, size_t n, size_t size, int (*cmp)(const void *, const void *)) {
    char *spare = malloc(n * size + 1);
    merge_sort(v, spare, n, size, cmp);
    free(spare);
}

typedef struct { Bytes *to; unsigned byte; int n; } BitsOut;

static void bits(BitsOut *b, unsigned v, int n) {
    while (n--) {
        b->byte = b->byte << 1 | (v >> n & 1);
        if (++b->n == 8) { put8(b->to, b->byte); b->byte = b->n = 0; }
    }
}

// DefineShape: three triangles that all start at the same point, in one red fill.
static void put_fan(Bytes *out, int id) {
    Bytes t = {0};
    put16(&t, id);
    put8(&t, 0);                                                // an empty box
    put8(&t, 1); put8(&t, 0); put8(&t, 255); put8(&t, 0); put8(&t, 0);   // one plain fill
    put8(&t, 0);                                                // no lines
    BitsOut b = {&t, 0, 0};
    bits(&b, 1, 4); bits(&b, 0, 4);
    bits(&b, 0, 1); bits(&b, 4, 5); bits(&b, 1, 1);             // fill 1 from here on
    static const int corners[3][2][2] = {{{100, 0}, {100, 90}}, {{-80, 20}, {-80, -70}}, {{30, 100}, {-40, 120}}};
    for (int i = 0; i < 3; i++) {
        int x = 0, y = 0;
        for (int k = 0; k < 3; k++) {
            const int tx = k < 2 ? corners[i][k][0] : 0, ty = k < 2 ? corners[i][k][1] : 0;
            bits(&b, 3, 2); bits(&b, 8, 4); bits(&b, 1, 1);     // a line, 10 bits each way
            bits(&b, (unsigned)(tx - x) & 1023, 10); bits(&b, (unsigned)(ty - y) & 1023, 10);
            x = tx, y = ty;
        }
    }
    bits(&b, 0, 6);
    while (b.n) bits(&b, 0, 1);
    put_tag(out, 2, t);
}

static Movie *fan(void) {
    Bytes t = {0};
    put_fan(&t, 5);
    show_frame(&t);
    return load_movie(t);
}

static int same_outlines(const Movie *a, const Movie *b) {
    for (int i = 0; i < 65536; i++) {
        if (a->chars[i].type != CHAR_SHAPE) continue;
        const Shape *s = a->chars[i].ptr, *t = b->chars[i].ptr;
        if (s->nfills != t->nfills) return 0;
        for (int k = 0; k < s->nfills; k++) {
            const ShapeFill *f = &s->fills[k], *g = &t->fills[k];
            if (f->npoints != g->npoints || f->nloops != g->nloops || memcmp(f->pts, g->pts, f->npoints * 8) ||
                memcmp(f->loop_start, g->loop_start, (f->nloops + 1) * sizeof(int)))
                return 0;
        }
    }
    return 1;
}

static void any_qsort(const char *folder) {
    g_ties_backwards = 0;
    Movie *a = fan();
    g_ties_backwards = 1;
    Movie *b = fan();
    const Shape *s = a && a->chars[5].type == CHAR_SHAPE ? a->chars[5].ptr : NULL;
    check("a shape of three triangles from one point", s && s->nfills == 1 && s->fills[0].npoints >= 9);
    check("its outline is the same whatever qsort does with ties", a && b && same_outlines(a, b));
    swf_free(a);
    swf_free(b);
    if (folder) {
        char path[1024], err[256];
        snprintf(path, sizeof path, "%s/game/main.swf", folder);
        g_ties_backwards = 0;
        a = swf_load(path, err, sizeof err);
        g_ties_backwards = 1;
        b = swf_load(path, err, sizeof err);
        check("and so are all of MAIN.swf's", a && b && same_outlines(a, b));
        swf_free(a);
        swf_free(b);
    }
    g_ties_backwards = 0;
}

// ---- the game's own files ----

static Movie *game_movie(const char *path, int is_level) {
    char err[256];
    Movie *m = swf_load(path, err, sizeof err);
    if (m) cc_prepare_movie(m, is_level);
    return m;
}

// 1 if the file's shapes come out of a cut file as they are cut here
static int game_file(const char *path, int is_level, size_t *bytes) {
    Movie *plain = game_movie(path, is_level), *m = game_movie(path, is_level);
    if (!plain || !m || !cut_to_file(game_movie(path, is_level))) return 0;
    *bytes += file_size(g_path);
    CutFile *c = cut_read(g_path);
    if (!c) return 0;
    render_tessellate_all(plain);
    render_tessellate_cut(m, c);
    int found, missing;
    cut_counts(c, &found, &missing);
    int ok = missing == 0 && same_movie(plain, m);
    if (!ok) printf("      %s: %d fills found, %d not\n", path, found, missing);
    cut_free(c);
    swf_free(m);
    swf_free(plain);
    unlink(g_path);
    return ok;
}

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void the_games_own(const char *folder) {
    enum { WORKERS = 4 };
    char *paths[1024];
    int n = 0, nlevels = 0;
    for (int d = 0; d < 2; d++) {
        char dir[1024];
        snprintf(dir, sizeof dir, "%s/%s", folder, d ? "levels" : "game");
        DIR *at = opendir(dir);
        for (struct dirent *e; at && (e = readdir(at)) && n < 1024;) {
            size_t len = strlen(e->d_name);
            int small = 1;   // (the emulator's folder has each file's name in capitals too)
            for (const char *c = e->d_name; *c; c++) small &= !(*c >= 'A' && *c <= 'Z');
            if (len < 4 || strcmp(e->d_name + len - 4, ".swf") || !small) continue;
            paths[n] = malloc(strlen(dir) + len + 2);
            sprintf(paths[n++], "%s/%s", dir, e->d_name);
        }
        if (at) closedir(at);
        if (!d) nlevels = n;
    }
    nlevels = n - nlevels;
    qsort(paths, n, sizeof *paths, by_name);   // game/ before levels/
    int results[2], failed = 0;
    if (pipe(results)) return;
    fflush(stdout);
    for (int w = 0; w < WORKERS; w++) {
        if (fork()) continue;
        size_t bytes = 0;
        int bad = 0;
        snprintf(g_path, sizeof g_path, "/tmp/cc_cut_test_%d.cut", (int)getpid());
        for (int i = w; i < n; i += WORKERS) bad += !game_file(paths[i], i >= n - nlevels, &bytes);
        size_t out[2] = {bad, bytes};
        fflush(stdout);
        _exit(write(results[1], out, sizeof out) != sizeof out);
    }
    size_t total = 0;
    for (int w = 0; w < WORKERS; w++) {
        int status = 1;
        size_t in[2] = {1, 0};
        wait(&status);
        if (status || read(results[0], in, sizeof in) != sizeof in) { failed++; continue; }
        failed += in[0];
        total += in[1];
    }
    char what[160];
    snprintf(what, sizeof what, "all %d files of the game come out the same (%.1f MB cut)", n, total / 1048576.0);
    check(what, n > 0 && !failed);
    for (int i = 0; i < n; i++) free(paths[i]);
}

int main(int argc, char **argv) {
    snprintf(g_path, sizeof g_path, "/tmp/cc_cut_test_%d.cut", (int)getpid());
    made_shapes();
    any_qsort(argc > 1 ? argv[1] : NULL);
    if (argc > 1) the_games_own(argv[1]);
    if (g_failed) printf("%d failed\n", g_failed);
    else printf("all good\n");
    return g_failed != 0;
}
