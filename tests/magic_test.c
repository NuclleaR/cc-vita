// The glow of the magic button on the game's own scripts: each character has one, of its own magic,
// and it goes when the button is let go. (Without a magic type it ran through every magic's glow
// and stayed on the knight.)
//
// magic_test GAME_DIR    (nothing to test without it)
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "../src/as.h"
#include "../src/as_render.h"
#include "../src/cc_host.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

// ---- the game's files ----

static const char *g_folder;
static struct { char name[64]; Movie *m; } g_files[64];
static int g_nfiles;

static Movie *from_folder(AsVm *vm, const char *url) {
    (void)vm;
    const char *base = strrchr(url, '/');
    base = base ? base + 1 : url;
    for (int i = 0; i < g_nfiles; i++)
        if (!strcasecmp(g_files[i].name, base)) return g_files[i].m;
    static const char *const dirs[] = {"game", "levels"};
    for (int i = 0; i < 2; i++) {
        char dir[1024], path[1400] = "", err[256];
        snprintf(dir, sizeof dir, "%s/%s", g_folder, dirs[i]);
        DIR *d = opendir(dir);
        for (struct dirent *e; d && !path[0] && (e = readdir(d));)
            if (!strcasecmp(e->d_name, base)) snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (d) closedir(d);
        Movie *m = path[0] ? swf_load(path, err, sizeof err) : NULL;
        if (!m) continue;
        m->is_level = i == 1;
        cc_repair_level(m);
        if (g_nfiles < 64) {
            snprintf(g_files[g_nfiles].name, sizeof g_files[0].name, "%s", base);
            g_files[g_nfiles++].m = m;
        }
        return m;
    }
    return NULL;
}

// ---- playing ----

enum { KEY_ACCEPT = 2, KEY_START = 49, KEY_JUMP = 83, KEY_MAGIC = 69 };

static void ticks(AsVm *vm, int n) {
    for (int i = 0; i < n; i++) { as_tick(vm); as_gc(vm); }
}

static void press(AsVm *vm, int key, int n) {
    cc_keys[key] = 1;
    ticks(vm, n);
    cc_keys[key] = 0;
}

static AsVal look(AsVm *vm, const char *path) {
    int found;
    AsVal v = as_resolve_path(vm, vm->root, path, &found);
    return found ? v : as_undef();
}

// The glows there are to see, clips of the level's pool of effects (one that is over stays in the
// pool, on a frame with nothing in it); the magic of the last, its body's frame, in *magic.
static int glows(AsVm *vm, int *magic) {
    int n = 0;
    for (int i = 1; i <= 200; i++) {   // the pool: fx1 to fx200, taken in turn
        char path[80];
        snprintf(path, sizeof path, "loader.game.game.fx%d", i);
        AsVal fx = look(vm, path);
        strcat(path, ".body");
        AsVal body = look(vm, path);
        if (fx.t != V_OBJ || body.t != V_OBJ || fx.o->type != OBJ_MC || body.o->type != OBJ_MC) continue;
        AsMc *b = (AsMc *)body.o;
        float box[4];
        if (((AsMc *)fx.o)->frame != 2 || !((AsMc *)fx.o)->visible) continue;   // the glow is an effect's 3rd frame
        render_mc_bounds(b, b->m, box);
        if (!b->visible || box[2] <= box[0] || box[3] <= box[1]) continue;
        n++;
        *magic = b->frame;
    }
    return n;
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("left out: no folder of the game's files\n"); return 0; }
    g_folder = argv[1];
    Movie *m = from_folder(NULL, "MAIN.swf");
    if (!m) { printf("FAIL  no MAIN.swf in %s\n", g_folder); return 1; }
    AsVm *vm = as_new(from_folder);
    cc_host_init(vm);
    as_render_init(vm);
    vm->root = as_mc_new(vm, m, &m->root, NULL, 0);

    // a knight is picked, then to a level with nobody near its start
    ticks(vm, 150);
    static const int to_play[] = {KEY_JUMP, KEY_ACCEPT, KEY_START, KEY_ACCEPT, KEY_JUMP};
    for (int i = 0; i < 5; i++) { press(vm, to_play[i], 2); ticks(vm, 148); }
    AsVal go = look(vm, "f_ChangeLevel"), level = as_strv(as_str(vm, "../level4/level4.swf"));
    if (go.t == V_OBJ) as_call(vm, go, as_objv(&vm->root->obj), 1, &level);
    ticks(vm, 200);
    AsVal set = look(vm, "f_SetPlayerMagic");
    check("a knight is in the level", look(vm, "loader.game.game.p1").t == V_OBJ && set.t == V_OBJ);
    if (g_failed) return 1;

    int none = 0, many = 0, stays = 0;
    for (int type = 1; type <= 31; type++) {
        AsVal p1 = look(vm, "loader.game.game.p1"), args[3] = {p1, as_num(type), as_num(1)};
        as_call(vm, set, as_objv(&vm->root->obj), 3, args);
        as_set(vm, p1, as_atom(vm, "health"), as_num(100));
        int magic = 0, first = 0, seen = 0, mixed = 0;
        cc_keys[KEY_MAGIC] = 1;
        for (int i = 0; i < 20; i++) {
            ticks(vm, 1);
            if (!glows(vm, &magic)) continue;
            if (!seen++) first = magic;
            mixed |= magic != first;
        }
        cc_keys[KEY_MAGIC] = 0;
        ticks(vm, 60);
        const int left = glows(vm, &magic);
        if (!seen || mixed || left)
            printf("      character %d: seen in %d of 20 ticks%s, %d left after two seconds\n", type, seen,
                   mixed ? ", of several magics" : "", left);
        none += !seen;
        many += mixed;
        stays += left > 0;
    }
    check("the magic button makes every character glow", !none);
    check("with one magic, its own", !many);
    check("and the glow goes when it is let go", !stays);

    if (g_failed) printf("%d failed\n", g_failed);
    else printf("all good\n");
    return g_failed != 0;
}
