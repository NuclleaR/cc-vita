// Exit to Main Menu on the game's own loading screen: it goes on while the title's files are read
// (it stood still until they were in), and is handed on without a jump, from the game to the wait
// and from the wait to the title.
//
// loading_test GAME_DIR    (nothing to test without it)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/as.h"
#include "../src/as_render.h"
#include "../src/cc_host.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

static Movie *g_loading;

static Movie *only_loading(AsVm *vm, const char *url) {
    (void)vm;
    return strstr(url, "LOADING.swf") ? g_loading : NULL;
}

// what is drawn: every shape, where and in which colours
static uint64_t picture(AsVm *vm, int *shapes) {
    static DrawList dl;
    render_begin(&dl);
    dl.view[2] = 960;
    dl.view[3] = 544;
    float k = 960 / g_loading->stage_w;
    as_render_mc(vm->root, (Mat){k / 20, 0, 0, k / 20, 0, 0}, CX_IDENTITY, &dl);
    uint64_t h = 1469598103934665603u;
    for (int i = 0; i < dl.n; i++) {
        const DrawItem *it = &dl.items[i];
        const struct { const Mesh *mesh; Mat m; float tint[4]; } part = {
            it->mesh, it->m, {it->tint[0], it->tint[1], it->tint[2], it->tint[3]}};
        for (size_t b = 0; b < sizeof part; b++) h = (h ^ ((const uint8_t *)&part)[b]) * 1099511628211u;
    }
    for (int i = 0; i < dl.ncv; i++) h = (h ^ dl.cv[i]) * 1099511628211u;
    *shapes = dl.n;
    return h;
}

static AsVm *new_game(void) {
    AsVm *vm = as_new(only_loading);
    cc_host_init(vm);
    as_render_init(vm);
    vm->root = as_mc_new(vm, g_loading, &g_loading->root, NULL, 0);   // (never on its first frame: empty)
    return vm;
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("(nothing to test without GAME_DIR)\n"); return 0; }
    char path[1024], err[256];
    snprintf(path, sizeof path, "%s/game/LOADING.swf", argv[1]);
    g_loading = swf_load(path, err, sizeof err);
    if (!g_loading) { printf("FAIL  %s: %s\n", path, err); return 1; }
    cc_prepare_movie(g_loading, 0);

    AsVm *game = new_game();
    cc_loading_attach(game);
    for (int i = 0; i < 5; i++) as_tick_clip(game, as_mc_child(game->root, as_atom(game, "cc_loading")));   // a game goes on for a while first
    int in = 0, shapes = 0;
    while (in < 90 && !cc_loading_cover(game)) in++;
    const uint64_t left = picture(game, &shapes);
    check("the loading screen covers the game", in > 0 && in < 89 && shapes > 10);
    as_free(game);

    AsVm *wait = cc_loading_wait(only_loading);
    check("the wait starts with a loading screen", wait && cc_loading_busy(wait));
    if (g_failed) return 1;
    check("on the picture the game left", picture(wait, &shapes) == left);
    uint64_t last = left;
    int still = 0, longest = 0, fewest = shapes;
    for (int i = 0; i < 450; i++) {   // 15 s
        cc_loading_wait_tick(wait);
        as_gc(wait);
        const uint64_t now = picture(wait, &shapes);
        still = now == last ? still + 1 : 0;
        if (still > longest) longest = still;
        if (shapes < fewest) fewest = shapes;
        last = now;
    }
    printf("      in 15 s the longest without a change: %d of 450 pictures; %d shapes at the least\n", longest, fewest);
    check("it goes on while files are read", longest < 6);
    check("and covers the screen all the time", cc_loading_busy(wait) && fewest > 10);
    cc_loading_wait_end(wait);

    AsVm *title = new_game();
    cc_loading_reveal(title);
    check("the title starts on the picture the wait left", picture(title, &shapes) == last);
    int out = 0;
    while (out < 150 && cc_loading_busy(title)) { as_tick(title); out++; }
    check("and the loading screen goes out over it", out > 0 && out < 150);
    as_free(title);

    AsVm *none = cc_loading_wait(NULL);
    check("without LOADING.swf there is no wait", !none);

    if (g_failed) printf("%d failed\n", g_failed);
    else printf("all good\n");
    return g_failed != 0;
}
