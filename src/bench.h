// CC Bench: the game plays levels by itself, the same way every time, and says what they took.
// Platform-free: what to play, what player 1 holds, and the report; main.c (CC_BENCH) runs the game,
// tells it the times and draws.
#ifndef CC_BENCH_H
#define CC_BENCH_H

#include <stdint.h>

#include "as.h"
#include "render.h"

#define BENCH_MAX_LEVELS 32

// ---- what to play ----
// bench.cfg, a line each, all of them optional:
//   ticks = 900          how long in each level (30 a second)
//   levels = 11 9 7
//   msaa = 4             the edges' smoothing: 0, 2 or 4
typedef struct {
    int ticks, msaa;
    int nlevels, levels[BENCH_MAX_LEVELS];
} BenchPlan;

void bench_plan(BenchPlan *p, const char *cfg);   // cfg: the file's text, or NULL

// ---- a run ----

typedef enum {
    BENCH_TO_THE_GAME,    // through the menus, to where a level can be asked for
    BENCH_TO_THE_LEVEL,   // asked for, loading
    BENCH_PLAYING,
    BENCH_PLAYED,         // its time is over: bench_report, then bench_next
    BENCH_DONE,           // the last one too
} BenchState;

// One picture of the game, in ms.
typedef struct {
    float script, gc, list, draw, wait;   // wait: for the GPU and the screen
    float all;                            // since the one before
    float gpu;                            // -1: not measured in this one (bench_wants_gpu)
    long long actions;
    int triangles, draws, masks;
} BenchPicture;

typedef struct {
    BenchPlan plan;
    BenchState state;
    int at;                // plan.levels[at]
    int tick;              // of this state
    int reached;           // levels played so far
    BenchPicture *pictures;
    int npictures;
    void (*say)(const char *line);
    // where it is, for how long the screen stands still there
    char stage[64];
    uint64_t stage_from, last_shown, longest;
    int stage_pictures;
} Bench;

void bench_start(Bench *b, const BenchPlan *plan, void (*say)(const char *line));
void bench_end(Bench *b);

// What player 1 holds in the next tick (CCB_ bits).
uint32_t bench_buttons(const Bench *b);
// The same for the screens before the game (the intro, the title), by their own count.
uint32_t bench_press_through(int tick);
// For vm->time_ms: getTimer() goes by the ticks, so that a slow console plays the same as a fast one.
double bench_time_ms(AsVm *vm);
// After each tick. in: the file of the level or map that is on, NULL in the menus and while loading.
void bench_tick(Bench *b, AsVm *vm, const char *in);

// The time that is due for ticks, of what has gathered: at most one tick a picture, however slow the
// one before was. What is over goes to the next.
uint64_t bench_due(uint64_t gathered, uint64_t tick);

// Whether the coming picture's GPU time is to be measured. The CPU then waits for it, so that
// picture's other times don't count.
int bench_wants_gpu(const Bench *b);
void bench_measured(Bench *b, const BenchPicture *p);

// The level that is over, in lines to say().
void bench_report(Bench *b);
void bench_next(Bench *b);

// ---- how long the screen stands still ----
// now: microseconds since the app's start. A new name ends the stage before and says how it went.
void bench_stage(Bench *b, const char *name, uint64_t now);
void bench_shown(Bench *b, uint64_t now);   // a picture is on the screen

// ---- what a part of the picture takes ----
// The last picture is drawn again without a part of it.
typedef enum {
    BENCH_ALL,
    BENCH_NO_PICTURES,
    BENCH_NO_SMALL,
    BENCH_NO_LARGE,
    BENCH_NO_FILL,   // everything at one point: the vertices are worked out, nothing is filled
    BENCH_NOTHING,
    BENCH_WAYS
} BenchWay;

extern const char *const bench_way_names[BENCH_WAYS];
int bench_leaves_out(BenchWay way, const DrawItem *it, int is_mask);
float bench_share(const DrawItem *it);   // the part of the screen its box covers, 0..1

#endif
