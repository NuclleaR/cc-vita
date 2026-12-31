// What the 2026 build of the game has that the 2012 one, which the engine was made for, hasn't.
//
// build_2026_test [folder with the game's game/ and levels/]
#include <math.h>

#include "../src/as.h"
#include "../src/as_render.h"
#include "../src/cc_host.h"
#include "../src/render.h"
#include "swf_maker.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

static int near(float a, float b) { return fabsf(a - b) < 0.01f; }

static const Mat ONE = {1, 0, 0, 1, 0, 0};
static const CXform PLAIN = {{1, 1, 1, 1}, {0, 0, 0, 0}};
static const int BOX[4] = {40, 60, 50, 80};   // 10 x 20 twips
static const PictureOptions OPAQUE = {0, 0, 0, 255};

// ---- pictures (tag 148) ----

// What the movie's first frame draws.
static DrawList draw(Movie *m) {
    DrawList dl = {0};
    render_begin(&dl);
    if (m && m->root.nframes) render_display_list(m, &m->root.frames[0], ONE, PLAIN, 0, &dl);
    return dl;
}

static void a_picture_is_drawn(void) {
    Bytes t = {0};
    put_picture(&t, 3, BOX, (PictureOptions){5, 0, 0, 255});
    put_place(&t, 1, 3, NULL, 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    DrawList dl = draw(m);
    const DrawItem *it = dl.n == 1 ? &dl.items[0] : NULL;
    check("a picture is one thing to draw", it && it->bf);
    if (it && it->bf) {
        const Bitmap *b = it->bf->bitmap;
        check("with its size and points", b->w == 2 && b->h == 2 && b->rgba && b->rgba[0] == 100 && b->rgba[3] == 255 &&
                                              b->rgba[14] == 114);
        int corners = it->mesh->nverts == 6;
        for (int i = 0; corners && i < 6; i++) {
            Vertex v = render_item_vertex(&dl, it, i);
            float uv[2];
            render_item_uv(it, i, uv);
            corners = near(v.x, 40 + 10 * uv[0]) && near(v.y, 60 + 20 * uv[1]);
        }
        check("it covers its box, the first line at the top", corners);
    }
    const float *b = render_shape_bounds(m->chars[3].ptr);
    check("the scripts find its box as before", near(b[0], 40) && near(b[1], 60) && near(b[2], 50) && near(b[3], 80));
    swf_free(m);
}

static void more_bytes_behind_it(void) {
    Bytes t = {0};
    put_picture(&t, 3, BOX, OPAQUE);
    put_picture(&t, 4, BOX, (PictureOptions){31, 28, 0, 255});
    put_picture(&t, 5, BOX, (PictureOptions){2, 0, 0, 255});
    for (int i = 0; i < 3; i++) put_place(&t, 1 + i, 3 + i, NULL, 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    DrawList dl = draw(m);
    int all = dl.n == 3;
    for (int i = 0; all && i < 3; i++) all = dl.items[i].bf && dl.items[i].bf->bitmap->rgba[14] == 114;
    check("a picture with more bytes behind it is read, and the next one too", all);
    swf_free(m);
}

static void nothing_to_see(void) {
    Bytes t = {0};
    put_picture(&t, 3, BOX, (PictureOptions){0, 0, 0, 0});
    put_picture(&t, 4, BOX, (PictureOptions){0, 0, 6, 255});
    put_box(&t, 5, BOX);
    for (int i = 0; i < 3; i++) put_place(&t, 1 + i, 3 + i, NULL, 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    check("transparent, cut short or no picture at all: an invisible box", m && draw(m).n == 0);
    int boxes = m != NULL;
    for (int i = 3; boxes && i < 6; i++) {
        const float *b = render_shape_bounds(m->chars[i].ptr);
        boxes = near(b[0], 40) && near(b[3], 80);
    }
    check("and still a box for the scripts", boxes);
    swf_free(m);
}

static void as_a_mask(void) {
    Bytes t = {0};
    put_picture(&t, 3, BOX, OPAQUE);
    put_picture(&t, 4, BOX, OPAQUE);
    put_place(&t, 1, 3, NULL, 2);
    put_place(&t, 2, 4, NULL, 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    DrawList dl = draw(m);
    // its box to open the mask, what is seen through it, its box to close it
    check("as a mask it is its box, once", dl.n == 3 && !dl.items[0].bf && dl.items[1].bf && !dl.items[2].bf);
    swf_free(m);
}

// What the GPU makes of a picture's colour (0..255) in channel k: times the tint, less sub.
static float seen(const DrawItem *it, int k, float c) {
    const float v = c * it->tint[k] - it->sub[k] * 255;
    return v < 0 ? 0 : v;
}

// The skies' hours of the day, the shadows and the zones are pictures with a colour added.
static void coloured(void) {
    static const int one[4] = {256, 256, 256, 256}, dusk[4] = {-60, 0, -10, 0}, glass[4] = {-255, 0, -255, -130};
    static const int half[4] = {128, 256, 256, 128};
    Bytes t = {0};
    put_picture(&t, 3, BOX, OPAQUE);
    put_picture(&t, 4, BOX, (PictureOptions){0, 0, 0, 90});
    put_coloured(&t, 1, 3, one, dusk);
    put_coloured(&t, 2, 3, one, glass);
    put_coloured(&t, 3, 3, half, dusk);
    put_coloured(&t, 4, 4, one, dusk);
    show_frame(&t);
    Movie *m = load_movie(t);
    DrawList dl = draw(m);
    check("four coloured pictures", dl.n == 4);
    if (dl.n == 4) {
        const DrawItem *it = dl.items;
        int exact = 1;
        for (int c = 100; c < 116; c++)
            exact = exact && fabsf(seen(&it[0], 0, c) - (c - 60)) < 1 && fabsf(seen(&it[0], 1, c) - c) < 1 &&
                    fabsf(seen(&it[0], 2, c) - (c - 10)) < 1;
        check("a colour taken from a picture is taken from each of its points", exact && near(it[0].tint[3], 1));
        check("an added opacity counts too", near(it[1].tint[3], 125 / 255.0f) && seen(&it[1], 0, 110) < 1 &&
                                                 fabsf(seen(&it[1], 1, 110) - 110) < 1);
        check("after the multiplication", fabsf(seen(&it[2], 0, 160) - 20) < 1 && near(it[2].tint[3], 0.5f));
        check("a see-through picture takes nothing from what is behind it", !it[3].sub[0] && !it[3].sub[1] && !it[3].sub[2]);
    }
    swf_free(m);
}

// The platform makes a texture of each picture as it comes in, and frees the points.
static int g_taken, g_gone;
static void take(Bitmap *b) {
    g_taken++;
    free(b->rgba);
    b->rgba = NULL;
    b->tex = &g_taken;
}
static void gone(Bitmap *b) { g_gone += b->tex == &g_taken; }

static void textures(void) {
    swf_bitmap_loaded = take;
    swf_bitmap_gone = gone;
    Bytes t = {0};
    put_picture(&t, 3, BOX, OPAQUE);
    put_picture(&t, 4, BOX, OPAQUE);
    put_place(&t, 1, 3, NULL, 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    check("the platform gets each picture once", g_taken == 2 && g_gone == 0);
    swf_free(m);
    check("and hears of it when it goes, to free its texture", g_gone == 2);
    swf_bitmap_loaded = swf_bitmap_gone = NULL;
}

// The 2026 build draws its pictures from tag 148 and still has the old ones in its files, with
// no shape that is filled with them: sky2.swf 32 MB, for which the Vita had no room.
static long g_points;
static void count_points(Bitmap *b) { g_points += (long)b->w * b->h; }

static void pictures_nothing_draws(void) {
    swf_bitmap_loaded = take;
    swf_bitmap_gone = gone;
    g_taken = g_gone = 0;
    Bytes t = {0};
    put_bitmap(&t, 1, 8, 8, 50);      // in no shape
    put_bitmap(&t, 2, 8, 8, 60);
    put_filled_square(&t, 3, 2);
    put_filled_square(&t, 4, 2);
    put_filled_square(&t, 5, 6);      // (its picture comes after it)
    put_bitmap(&t, 6, 4, 4, 70);
    put_filled_square(&t, 7, 9);      // there is no such picture
    for (int i = 0; i < 4; i++) put_place(&t, 1 + i, (const int[]){3, 4, 5, 7}[i], NULL, 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    if (!m) { check("the movie of the old pictures", 0); return; }
    check("a picture that no shape is filled with is not read", g_taken == 2);
    DrawList dl = draw(m);
    int right = dl.n == 4 && !dl.items[3].bf;   // (the last in a plain colour, as before)
    for (int i = 0; right && i < 3; i++) right = dl.items[i].bf && dl.items[i].bf->bitmap->id == (i < 2 ? 2 : 6);
    check("the others are drawn, each where it was", right);
    swf_free(m);
    check("and only they are let go", g_gone == 2);
    swf_bitmap_loaded = swf_bitmap_gone = NULL;
}

// ---- what a list of things to draw says of itself ----

// The frames-a-second counter is a list of its own, made after the game's: the log's slow frames
// said "90 tris 45 draws", the counter's, whatever the game had drawn.
static void each_list_counts_its_own(void) {
    Bytes t = {0};
    put_picture(&t, 3, BOX, OPAQUE);
    for (int i = 0; i < 5; i++) put_place(&t, 1 + i, 3, NULL, 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    DrawList game = draw(m);
    DrawList counter = {0};
    render_begin(&counter);
    render_char(m, 3, ONE, PLAIN, 0, &counter);
    check("the game's list still has its own numbers when another is made", game.stats.draws == 5 && game.stats.triangles == 10);
    check("and the other has its own", counter.stats.draws == 1 && counter.stats.triangles == 2);
    render_begin(&game);
    check("a list that starts again counts from nothing", game.stats.draws == 0 && counter.stats.draws == 1);
    swf_free(m);
}

// ---- scripts ----

static Movie *no_files(AsVm *vm, const char *url) { (void)vm; (void)url; return NULL; }

static void put_script(Bytes *out, Bytes actions) {
    put8(&actions, 0);
    put_tag(out, 12, actions);
}

static AsVal var(AsVm *vm, AsMc *mc, const char *name) {
    return mc ? as_get(vm, as_objv(&mc->obj), as_atom(vm, name)) : as_undef();
}

static void scripts(void) {
    Bytes hud = {0};   // a clip that asks for console_version in its first frame
    put16(&hud, 10);
    put16(&hud, 1);
    Bytes a = {0};
    push_text(&a, "seen");
    push_text(&a, "console_version");
    put8(&a, OP_GET_VARIABLE);
    put8(&a, OP_SET_VARIABLE);
    put_script(&hud, a);
    show_frame(&hud);
    put16(&hud, 0);

    Bytes t = {0};
    put_tag(&t, 39, hud);
    a = (Bytes){0};
    push_text(&a, "console_version");
    push_bool(&a, 0);
    put8(&a, OP_SET_VARIABLE);
    push_text(&a, "magic");   // magic = GetMagicTypeOverride(5, 1)
    push_int(&a, 1);
    push_int(&a, 5);
    push_int(&a, 2);
    push_text(&a, "GetMagicTypeOverride");
    put8(&a, OP_CALL_FUNCTION);
    put8(&a, OP_SET_VARIABLE);
    put_script(&t, a);
    put_place(&t, 1, 10, "hud1", 0);
    put_place(&t, 2, 10, "hud4", 0);
    put_place(&t, 3, 10, "other", 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    if (!m) { check("the movie of the scripts", 0); return; }

    AsVm *vm = as_new(no_files);
    cc_host_init(vm);
    vm->root = as_mc_new(vm, m, &m->root, NULL, 0);
    for (int i = 0; i < 3; i++) as_tick(vm);
    AsVal magic = var(vm, vm->root, "magic");
    check("a character fights with its own magic", magic.t != V_UNDEF && as_tonum(vm, magic) == 5);
    static const struct { const char *clip; int want; } seen[] = {{"hud1", 1}, {"hud4", 1}, {"other", 0}};
    for (int i = 0; i < 3; i++) {
        char what[120];
        snprintf(what, sizeof what, "console_version is %s in the frames of %s", seen[i].want ? "true" : "the script's own", seen[i].clip);
        AsVal v = var(vm, as_mc_child(vm->root, as_atom(vm, seen[i].clip)), "seen");
        check(what, as_tobool(vm, v) == seen[i].want);
    }
    as_free(vm);
    swf_free(m);
}

// ---- the game's own files ----

static void the_games_own(const char *folder) {
    static const struct { const char *file; int id, w, h; } known[] = {
        {"game/sky1.swf", 2, 1024, 1024}, {"game/sky5.swf", 3, 939, 345},    {"game/sky5.swf", 10, 940, 319},
        {"game/menu.swf", 720, 332, 249}, {"levels/level11.swf", 380, 356, 356},
    };
    for (size_t i = 0; i < sizeof known / sizeof *known; i++) {
        char path[1024], err[256], what[200];
        snprintf(path, sizeof path, "%s/%s", folder, known[i].file);
        Movie *m = swf_load(path, err, sizeof err);
        const Shape *s = m && m->chars[known[i].id].type == CHAR_SHAPE ? m->chars[known[i].id].ptr : NULL;
        const Bitmap *b = s && s->nbfills == 1 ? s->bfills[0].bitmap : NULL;
        snprintf(what, sizeof what, "%s, picture %d", known[i].file, known[i].id);
        check(what, b && b->w == known[i].w && b->h == known[i].h);
        swf_free(m);
    }
    // the skies' own pictures and nothing more, in MB of texture
    static const struct { const char *file; double mb; } skies[] = {{"sky1", 4}, {"sky2", 4}, {"sky5", 3}};
    for (size_t i = 0; i < sizeof skies / sizeof *skies; i++) {
        char path[1024], err[256], what[200];
        snprintf(path, sizeof path, "%s/game/%s.swf", folder, skies[i].file);
        g_points = 0;
        swf_bitmap_loaded = count_points;
        swf_free(swf_load(path, err, sizeof err));
        swf_bitmap_loaded = NULL;
        const double mb = g_points * 4 / 1048576.0;
        snprintf(what, sizeof what, "%s.swf takes %.1f MB of texture, at most %.0f", skies[i].file, mb, skies[i].mb);
        check(what, mb > 0 && mb <= skies[i].mb);
    }
}

int main(int argc, char **argv) {
    a_picture_is_drawn();
    more_bytes_behind_it();
    nothing_to_see();
    as_a_mask();
    coloured();
    textures();
    pictures_nothing_draws();
    each_list_counts_its_own();
    scripts();
    if (argc > 1) the_games_own(argv[1]);
    if (g_failed) printf("%d failed\n", g_failed);
    else printf("all good\n");
    return g_failed != 0;
}
