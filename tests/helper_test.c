// The Marsh's big helper (level 60, he comes with the boss's intro), out of health: he dies. His
// standing pose looks at his health, which puts him down, and then has him walk: f_NPCWalk stood him
// up again, that pose looked at his health... until the memory was full and the game was gone.
//
// helper_test GAME_DIR    (nothing to test without it)
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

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

enum { KEY_ACCEPT = 2, KEY_START = 49, KEY_JUMP = 83 };

static AsVm *vm;

static void ticks(int n) {
    for (int i = 0; i < n; i++) { as_tick(vm); as_gc(vm); }
}

static AsVal look(const char *path) {
    int found;
    AsVal v = as_resolve_path(vm, vm->root, path, &found);
    return found ? v : as_undef();
}

static AsVal get(AsVal o, const char *name) { return as_get(vm, o, as_atom(vm, name)); }
static double num(AsVal o, const char *name) { return as_tonum(vm, get(o, name)); }
static int is(AsVal o, const char *name) { return as_tobool(vm, get(o, name)); }
static void set(AsVal o, const char *name, AsVal v) { as_set(vm, o, as_atom(vm, name), v); }

static AsVal call(const char *name, int argc, AsVal *argv) {
    return as_call(vm, look(name), as_objv(&vm->root->obj), argc, argv);
}

static int in_pose(AsVal who, const char *label) {
    return ((AsMc *)who.o)->frame == as_mc_frame_of((AsMc *)who.o, as_strv(as_str(vm, label)));
}

// To level 60, and there to the place where the boss's intro begins; the helper it brings.
static AsVal to_the_helper(void) {
    vm = as_new(from_folder);
    cc_host_init(vm);
    as_render_init(vm);
    Movie *m = from_folder(vm, "MAIN.swf");
    vm->root = as_mc_new(vm, m, &m->root, NULL, 0);
    ticks(150);
    static const int to_play[] = {KEY_JUMP, KEY_ACCEPT, KEY_START, KEY_ACCEPT, KEY_JUMP};
    for (int i = 0; i < 5; i++) {
        cc_keys[to_play[i]] = 1;
        ticks(2);
        cc_keys[to_play[i]] = 0;
        ticks(148);
    }
    AsVal level = as_strv(as_str(vm, "../level60/level60.swf"));
    call("f_ChangeLevel", 1, &level);
    for (int i = 0; i < 8; i++) {   // until its opening scene is over, which has the camera
        ticks(50);
        AsVal p1 = look("loader.game.game.p1");   // (the first enemies are there already)
        if (p1.t == V_OBJ) set(p1, "health", as_num(9999));
    }

    // the places along the way go by the camera, looked at while it moves: all up to the intro's (8)
    // are behind it now, the next far ahead
    AsVal places = look("a_sortedWP"), p1 = look("loader.game.game.p1");
    AsObj *o = places.t == V_OBJ ? places.o : NULL;
    if (!o || o->nitems < 10 * 3 || p1.t != V_OBJ) return as_undef();
    double was[10];
    for (int i = 0; i < 10; i++) was[i] = as_tonum(vm, o->items[i * 3]);
    for (int i = 0; i < 10; i++) o->items[i * 3] = as_num(i < 9 ? -1e6 + i : 1e6);
    set(p1, "x", as_num(num(p1, "x") + 200));
    for (int i = 0; i < 60 && look("loader.v1").t != V_OBJ; i++) ticks(1);
    for (int i = 0; i < 10; i++) o->items[i * 3] = as_num(was[i]);
    return look("loader.v1");
}

// He stands by the one he is after, who is in the air: a few steps and he is there, with nothing to
// hit and nowhere to go.
static void by_his_prey(AsVal helper) {
    AsVal p1 = look("loader.game.game.p1");
    set(p1, "health", as_num(100));
    set(p1, "alive", as_bool(1));
    set(p1, "body_y", as_num(-150));
    set(helper, "prey", p1);
    set(helper, "follow", as_bool(0));
    set(helper, "priority", as_num(1));
    set(helper, "x", get(p1, "x"));
    set(helper, "y", get(p1, "y"));
    call("f_StandType2", 1, &helper);
}

static int play(int health) {
    AsVal helper = to_the_helper();
    const int here = helper.t == V_OBJ && helper.o->type == OBJ_MC && is(helper, "beefy") && is(helper, "alive");
    check("the boss's intro brings the big helper", here);
    if (!here) return 1;
    set(helper, "health", as_num(health));
    by_his_prey(helper);
    AsMc *clip = (AsMc *)helper.o;
    uint32_t most = 0;   // poses in one tick
    int down = 0;
    for (int i = 0; i < 20; i++) {
        const uint32_t before = clip->gotos;
        as_tick(vm);
        if (clip->gotos - before > most) most = clip->gotos - before;
        as_gc(vm);
        down += in_pose(helper, "beefy_die");
    }
    if (most > 3) printf("      %u changes of pose in one tick\n", most);
    if (health > 0) {
        check("with health left he walks up to the one he is after", most <= 3 && !down && is(helper, "alive"));
        ticks(40);
        check("and is there two seconds later", is(helper, "active") && is(helper, "alive"));
    } else {
        check("with none he goes down and stays down", most <= 3 && down == 20 && !is(helper, "alive"));
        ticks(40);
        check("and is gone two seconds later", !is(helper, "active") && in_pose(helper, "blank"));
    }
    return g_failed != 0;
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("left out: no folder of the game's files\n"); return 0; }
    g_folder = argv[1];
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!from_folder(NULL, "MAIN.swf")) { printf("FAIL  no MAIN.swf in %s\n", g_folder); return 1; }

    // each in a process of its own, with memory for a game but not for all of the PC's
    static const int health[] = {9999, 0};
    for (int i = 0; i < 2; i++) {
        pid_t pid = fork();
        if (!pid) {
            setrlimit(RLIMIT_AS, &(struct rlimit){2000000000, 2000000000});
            setrlimit(RLIMIT_CORE, &(struct rlimit){0, 0});
            alarm(60);
            _exit(play(health[i]));
        }
        int status = 0;
        if (pid < 0 || waitpid(pid, &status, 0) != pid) status = -1;
        if (!WIFEXITED(status)) check(health[i] ? "the game goes on with him" : "the game goes on without him", 0);
        else g_failed += WEXITSTATUS(status) != 0;
    }
    printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed != 0;
}
