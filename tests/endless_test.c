// Scripts that never come to an end within one tick: two poses of a clip, the script of each sending
// it to the other. A long chain of them runs whole; an endless one is cut off, or its thrown away
// clips fill the memory (they are only collected between ticks).
#include <stdio.h>
#include <string.h>

#include "../src/as.h"
#include "swf_maker.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

static Movie *no_files(AsVm *vm, const char *url) { (void)vm; (void)url; return NULL; }

// ---- the movie: "man" with two poses, "other" beside him ----

enum { POSE_1 = 11, POSE_2 = 12, OTHER = 13, MAN = 20, OP_REMOVE = 28, OP_SPRITE = 39, OP_ACTIONS = 12 };

// a clip of one frame whose script is `what(this)`
static void put_clip(Bytes *out, int id, const char *what) {
    Bytes a = {0}, s = {0};
    push_text(&a, "this");
    put8(&a, OP_GET_VARIABLE);
    push_int(&a, 1);
    push_text(&a, what);
    put8(&a, OP_CALL_FUNCTION);
    put8(&a, 0x17);   // pop
    put8(&a, 0);
    put16(&s, id);
    put16(&s, 1);
    put_tag(&s, OP_ACTIONS, a);
    show_frame(&s);
    put16(&s, 0);
    put_tag(out, OP_SPRITE, s);
}

static Movie *two_poses(void) {
    Bytes t = {0}, man = {0}, gone = {0};
    put_clip(&t, POSE_1, "turn");
    put_clip(&t, POSE_2, "turn");
    put_clip(&t, OTHER, "seen");
    put16(&man, MAN);
    put16(&man, 2);
    put_place(&man, 1, POSE_1, "body", 0);
    show_frame(&man);
    put16(&gone, 1);
    put_tag(&man, OP_REMOVE, gone);
    put_place(&man, 1, POSE_2, "body", 0);
    show_frame(&man);
    put16(&man, 0);
    put_tag(&t, OP_SPRITE, man);
    put_place(&t, 1, MAN, "man", 0);
    put_place(&t, 2, OTHER, "other", 0);
    show_frame(&t);
    return load_movie(t);
}

// ---- what its scripts call ----

enum { ENOUGH = 100000 };   // an endless chain is let go here: the test goes on without the cut too
static int g_turns, g_want, g_seen, g_warnings;
static char g_warning[512];

static AsVal turn(AsVm *vm, AsVal this_, int argc, AsVal *argv) {
    (void)this_;
    AsMc *man = argc && argv[0].t == V_OBJ ? ((AsMc *)argv[0].o)->parent : NULL;
    if (man && ++g_turns < g_want) as_mc_goto(vm, man, !man->frame, 0);
    return as_undef();
}

static AsVal seen(AsVm *vm, AsVal this_, int argc, AsVal *argv) {
    (void)vm; (void)this_; (void)argc; (void)argv;
    g_seen++;
    return as_undef();
}

static void warned(AsVm *vm, const char *text) {
    (void)vm;
    g_warnings++;
    snprintf(g_warning, sizeof g_warning, "%s", text);
}

static AsVm *play(Movie *m, int want) {
    AsVm *vm = as_new(no_files);
    vm->warn = warned;
    vm->root = as_mc_new(vm, m, &m->root, NULL, 0);
    as_def_fn(vm, vm->global, "turn", turn);
    as_def_fn(vm, vm->global, "seen", seen);
    g_turns = g_seen = g_warnings = 0;
    g_want = want;
    as_tick(vm);
    return vm;
}

int main(void) {
    Movie *m = two_poses();
    if (!m) { check("the movie of two poses", 0); return 1; }

    // the longest in the game is 5 (all levels played with their waves, 2026-12-31)
    AsVm *vm = play(m, 40);
    check("forty changes of pose in one tick are all made", g_turns == 40 && !g_warnings);
    as_free(vm);

    vm = play(m, ENOUGH);
    if (g_turns >= 1000) printf("      %d changes of pose in one tick\n", g_turns);
    check("a pose that calls the other, and that one it, does not go on for ever", g_turns < 1000);
    check("the clip beside them had its turn", g_seen == 1);
    // (the man's frame and his body's are both cut off)
    if (g_warnings != 2) printf("      %d warnings, the last: %s\n", g_warnings, g_warning);
    check("the log says whose scripts they are", g_warnings == 2 && strstr(g_warning, "man.body"));

    // the next tick is a new start
    int before = g_turns;
    AsMc *man = as_mc_child(vm->root, as_atom(vm, "man"));
    if (man) as_mc_goto(vm, man, !man->frame, 0);
    g_want = g_turns + 40;
    as_tick(vm);
    check("in the next tick scripts run as ever", man && g_turns == before + 40);
    as_free(vm);

    printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed != 0;
}
