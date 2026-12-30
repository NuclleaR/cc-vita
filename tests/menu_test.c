// The title's menu on the game's own MENU.swf: the 2012 build's panel and the 2026 build's have
// their buttons at other depths, and what belongs to neither menu must not be seen.
//
// menu_test GAME_DIR    (nothing to test without it)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/as.h"
#include "../src/as_render.h"
#include "../src/cc_host.h"
#include "../src/render.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

static Movie *no_files(AsVm *vm, const char *url) { (void)vm; (void)url; return NULL; }

static const Mat ONE = {1, 0, 0, 1, 0, 0};
typedef struct { float x0, y0, x1, y1; } Box;   // stage pixels

static Box box_of(AsMc *mc) {
    float b[4];
    render_mc_bounds(mc, as_mc_global_matrix(mc), b);
    return (Box){b[0] / 20, b[1] / 20, b[2] / 20, b[3] / 20};
}

static AsMc *at(AsVm *vm, AsMc *from, const char *path) {
    int found;
    AsVal v = as_resolve_path(vm, from, path, &found);
    return found && v.t == V_OBJ && v.o->type == OBJ_MC ? (AsMc *)v.o : NULL;
}

static int by_top(const void *a, const void *b) {
    const float d = ((const Box *)a)->y0 - ((const Box *)b)->y0;
    return d < 0 ? -1 : d > 0;
}

// The text field's middle, by its own box in the file.
static int stands_on(AsMc *label, Box b) {
    if (!label->text) return 0;
    const Mat m = as_mc_global_matrix(label);
    const int32_t *r = label->text->bounds;
    const float x = (r[0] + r[1]) / 2.0f, y = (r[2] + r[3]) / 2.0f;
    const float cx = (m.a * x + m.c * y + m.tx) / 20, cy = (m.b * x + m.d * y + m.ty) / 20;
    return label->visible && cy > b.y0 && cy < b.y1 && fabsf(cx - (b.x0 + b.x1) / 2) < (b.x1 - b.x0) / 4;
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("left out: no folder of the game's files\n"); return 0; }
    char path[1024], err[256];
    snprintf(path, sizeof path, "%s/game/menu.swf", argv[1]);
    if (access(path, R_OK)) snprintf(path, sizeof path, "%s/game/MENU.swf", argv[1]);
    Movie *m = swf_load(path, err, sizeof err);
    if (!m) { printf("FAIL  %s\n", err); return 1; }

    AsVm *vm = as_new(no_files);
    cc_host_init(vm);
    as_render_init(vm);
    vm->root = as_mc_new(vm, m, &m->root, NULL, 0);
    cc_native_root_functions(vm, &vm->root->obj);
    for (int i = 0; i < 100; i++) as_tick(vm);
    cc_menu_wifi = 1;
    AsMc *panel = cc_menu_attach(vm, m->stage_w * 0.226f, m->stage_h * 0.635f);
    check("the file has the panel", panel != NULL);
    if (!panel) return 1;
    for (int i = 0; i < 3; i++) as_tick(vm);

    // What is seen of the panel, but for its labels: three buttons (the app draws Quit's itself).
    Box rows[64];
    int n = 0;
    AsMc *labels = at(vm, panel, "txtClip");
    for (int i = 0; i < panel->ndisp; i++) {
        AsMc *mc = panel->disp[i].kind == DISP_MC ? panel->disp[i].mc : NULL;
        if (mc && mc != labels && mc->visible && n < 64) rows[n++] = box_of(mc);
    }
    check("only Local Game, Multiplayer and Help & Options are seen", n == 3);
    if (n == 3) {
        qsort(rows, n, sizeof *rows, by_top);
        int even = 1, stage = 1;
        for (int i = 0; i < 3; i++) {
            even = even && fabsf(rows[i].x0 - rows[0].x0) < 1 && fabsf(rows[i].x1 - rows[0].x1) < 1;
            stage = stage && rows[i].x0 >= 0 && rows[i].y0 >= 0 && rows[i].x1 <= m->stage_w && rows[i].y1 <= m->stage_h;
        }
        check("one under the other, as wide as each other", even && rows[1].y0 > rows[0].y0 + 40 && rows[2].y0 > rows[1].y0 + 40);
        check("and wholly on the screen", stage);
        static const char *const names[] = {"textLocalGame", "textMultiplayer", "textOptions"};
        for (int i = 0; i < 3; i++) {
            char what[80];
            AsMc *l = labels ? at(vm, labels, names[i]) : NULL;
            snprintf(what, sizeof what, "%s stands on its button", names[i]);
            check(what, l && stands_on(l, rows[i]));
        }
    }

    // Quit, and the glow and the button's icon at the chosen one.
    static CcVert tris[4096];
    static const int order[] = {CC_MENU_PLAY, CC_MENU_WIFI, CC_MENU_OPTIONS, CC_MENU_QUIT};
    static const char *const called[] = {"Local Game", "Multiplayer", "Help & Options", "Quit"};
    int drawn = 1, icons = 1, cross = 1;
    for (int k = 0; k < 4; k++) {
        cc_menu_highlight(vm, panel, order[k]);
        as_tick(vm);
        int t = cc_menu_power_button(panel, ONE, tris, 4096);
        drawn = drawn && t > 0;
        for (int i = 0; i < t; i++)
            drawn = drawn && tris[i].x > 0 && tris[i].y > 0 && tris[i].x < m->stage_w * 20 && tris[i].y < m->stage_h * 20;
        Mat hm;
        AsMc *icon = cc_menu_highlight_clip(panel, &hm);
        if (!icon) { icons = 0; continue; }
        float b[4];
        render_mc_bounds(icon, mat_mul(mat_mul(vm->root->m, mat_mul(panel->m, hm)), icon->m), b);
        const float x = (b[0] + b[2]) / 40, y = (b[1] + b[3]) / 40;
        if (k < 3 && n == 3) {
            const int on = fabsf(x - rows[k].x1) < 30 && fabsf(y - rows[k].y1) < 30;
            if (!on) printf("      %s: its icon is at %.0f, %.0f, its corner at %.0f, %.0f\n", called[k], x, y, rows[k].x1, rows[k].y1);
            icons = icons && on;
        }
        const AsMc *art = icon;   // (the 2026 build has the icon inside another clip)
        while (art->def && art->def->nframes == 1 && art->ndisp && art->disp[0].mc) art = art->disp[0].mc;
        cross = cross && art->frame == 2;
    }
    check("Quit's button is drawn, on the screen", drawn);
    check("the chosen button has the icon at its corner", icons);
    check("and the icon is Cross", cross);

    // The empty news box behind the menu.
    int news = 0;
    AsMc *body = at(vm, vm->root, "body");
    for (int i = 0; body && i < body->ndisp; i++) {
        AsMc *mc = body->disp[i].mc;
        if (!mc || !mc->visible) continue;
        Box b = box_of(mc);
        news += b.x1 > b.x0 && b.y0 > m->stage_h / 2.0f;
    }
    check("the empty news box is not seen", !news);

    if (g_failed) printf("%d failed\n", g_failed);
    else printf("all good\n");
    return g_failed != 0;
}
