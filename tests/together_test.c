// What has to be the same on every console of a co-op game, so that a New 3DS can be one of them: its port
// runs on this engine too, but cuts its shapes on the PC, and has had other games before this one.
//
// together_test
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/as.h"
#include "../src/as_render.h"
#include "../src/cc_host.h"
#include "../src/net.h"
#include "../src/render.h"
#include "swf_maker.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

// ---- how large a shape is ----

static void whole_byte(BitsOut *b) {
    while (b->n) bits(b, 0, 1);
}

static void put_rect(Bytes *out, const int r[4]) {   // min x, min y, max x, max y
    BitsOut b = {out, 0, 0};
    bits(&b, 16, 5);
    bits(&b, r[0], 16); bits(&b, r[2], 16);
    bits(&b, r[1], 16); bits(&b, r[3], 16);
    whole_byte(&b);
}

// DefineShape (tag 2) or DefineShape4 (83): a filled box, and the size the file says it has. The
// newer tag has two: with the lines' thickness, and without it.
static void put_shape(Bytes *out, int tag, int id, const int size[4], const int with_lines[4], const int box[4]) {
    Bytes b = {0};
    put16(&b, id);
    if (tag == 83) put_rect(&b, with_lines);
    put_rect(&b, size);
    if (tag == 83) put8(&b, 0);
    put8(&b, 1);                                    // one fill: a colour
    put8(&b, 0); put8(&b, 200); put8(&b, 100); put8(&b, 50);
    if (tag == 83) put8(&b, 255);
    put8(&b, 0);                                    // no lines
    put8(&b, 0x10);                                 // one bit for a fill's number, none for a line's
    BitsOut r = {&b, 0, 0};
    bits(&r, 5, 6);                                 // go to a corner, with the fill
    bits(&r, 16, 5);
    bits(&r, box[0], 16); bits(&r, box[1], 16);
    bits(&r, 1, 1);
    const int w = box[2] - box[0], h = box[3] - box[1], edges[4][2] = {{w, 0}, {0, h}, {-w, 0}, {0, -h}};
    for (int i = 0; i < 4; i++) {
        bits(&r, 3, 2);                             // a straight edge
        bits(&r, 14, 4);
        bits(&r, 1, 1);
        bits(&r, edges[i][0], 16); bits(&r, edges[i][1], 16);
    }
    bits(&r, 0, 6);
    whole_byte(&r);
    put_tag(out, tag, b);
}

static int is(const float *b, const int box[4]) {
    return b[0] == box[0] && b[1] == box[1] && b[2] == box[2] && b[3] == box[3];
}

static void a_shape_is_as_large_as_its_file_says(void) {
    // (Flash rounds it: it is seldom what the outline comes to.)
    static const int SAYS[4] = {-3, 95, 304, 501}, LINES[4] = {-23, 75, 324, 521}, BOX[4] = {0, 100, 300, 500};
    Bytes t = {0};
    put_shape(&t, 2, 1, SAYS, NULL, BOX);
    put_shape(&t, 83, 2, SAYS, LINES, BOX);
    put_place(&t, 1, 1, "one", 0);
    show_frame(&t);
    Movie *m = load_movie(t);
    check("a movie with two shapes", m && m->chars[1].type == CHAR_SHAPE && m->chars[2].type == CHAR_SHAPE);
    if (!m || m->chars[1].type != CHAR_SHAPE || m->chars[2].type != CHAR_SHAPE) return;
    check("a shape is as large as its file says", is(render_shape_bounds(m->chars[1].ptr), SAYS));
    check("one of the newer kind, too: without its lines", is(render_shape_bounds(m->chars[2].ptr), SAYS));
    DrawList dl = {0};
    render_begin(&dl);
    render_display_list(m, &m->root.frames[0], (Mat){1, 0, 0, 1, 0, 0}, (CXform){{1, 1, 1, 1}, {0, 0, 0, 0}}, 0, &dl);
    check("and is drawn as its outline goes", dl.n == 1 && is(dl.items[0].mesh->bounds, BOX));
    check("the size stays after that", is(render_shape_bounds(m->chars[1].ptr), SAYS));
    swf_free(m);
}

// ---- the Necromancer's room ----

static int g_moved;

static AsVal set_xy(AsVm *vm, AsVal this_, int argc, AsVal *argv) {
    (void)vm; (void)this_; (void)argc; (void)argv;
    g_moved++;
    return as_undef();
}

static AsVal thing(AsVm *vm, AsVal in, const char *name) {
    AsVal v = as_objv(as_obj_new(vm, 0, NULL));
    as_set(vm, in, as_atom(vm, name), v);
    return v;
}

// An enemy over the back wall is put back in on every 15th tick of the game, not of the console: with
// a count of its own a console that has played before does it on other ticks than the others.
static void the_back_wall_by_the_games_own_ticks(void) {
    Bytes t = {0};
    show_frame(&t);
    Movie *m = load_movie(t);
    AsVm *vm = as_new(NULL);
    cc_host_init(vm);
    vm->root = as_mc_new(vm, m, &m->root, NULL, 0);
    AsVal root = as_objv(&vm->root->obj);
    as_set(vm, root, as_atom(vm, "level"), as_num(56));
    as_set(vm, root, as_atom(vm, "f_SetXY"), as_objv(as_native(vm, set_xy)));
    AsVal game = thing(vm, thing(vm, thing(vm, root, "loader"), "game"), "game"), enemy = thing(vm, game, "e_human1");
    static const struct { const char *name; double n; } IS[] = {{"active", 1}, {"alive", 1}, {"x", 50}, {"y", 0}};
    for (int i = 0; i < 4; i++) as_set(vm, enemy, as_atom(vm, IS[i].name), as_num(IS[i].n));
    static const double WALL[8] = {0, 0, 400, 100, 401, 1, -1, -1};   // a wall below it, and none above
    AsObj *walls = as_array_new(vm, 0);
    for (int i = 0; i < 8; i++) as_array_push(vm, walls, as_num(WALL[i]));
    as_set(vm, root, as_atom(vm, "a_BSP"), as_objv(walls));

    char when[200] = "";
    for (vm->tick = 3001; vm->tick <= 3045; vm->tick++) {
        g_moved = 0;
        for (int i = 0; i < 2; i++) cc_enemies_back_inside(vm);   // (asked twice: that doesn't count)
        if (g_moved) snprintf(when + strlen(when), sizeof when - strlen(when), " %u%s", vm->tick, g_moved == 2 ? "" : "?");
    }
    char what[300];
    snprintf(what, sizeof what, "an enemy over the back wall comes in on every 15th tick of the game:%s", when);
    check(what, !strcmp(when, " 3015 3030 3045"));
    as_free(vm);
    swf_free(m);
}

int main(void) {
    a_shape_is_as_large_as_its_file_says();
    the_back_wall_by_the_games_own_ticks();
    // (7 was before these two. A game with a console that has the one and not the other would come apart.)
    check("consoles without these can't join", NET_VERSION >= 8);
    printf(g_failed ? "%d failed\n" : "all good\n", g_failed);
    return g_failed != 0;
}
