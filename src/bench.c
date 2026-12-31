#include "bench.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cc_host.h"

#define SCREEN_W 960.0f
#define SCREEN_H 544.0f
#define GIVE_UP 9000          // ticks to reach a level: five minutes of the game's time
#define GPU_FROM 90           // of each 100 pictures, the ones whose GPU time is measured: together at the
                              // end, so that the others come as they do in the game
#define LATE_MS 50            // a picture missed at 30 a second, as in the game's log
#define STANDS_STILL 300000   // microseconds
#define LARGE (1 / 16.0f)     // of the screen

static void say(const Bench *b, const char *fmt, ...) {
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (b->say) b->say(line);
}

// ---- the plan ----

static int numbers(const char *s, int *out, int most) {
    int n = 0;
    for (char *end; n < most; s = end) {
        const long v = strtol(s, &end, 10);
        if (end == s) break;
        if (v > 0 && v < 1000) out[n++] = (int)v;
    }
    return n;
}

void bench_plan(BenchPlan *p, const char *cfg) {
    *p = (BenchPlan){.ticks = 900, .msaa = 4, .nlevels = 3, .levels = {11, 9, 7}};
    while (cfg && *cfg) {
        char line[256];
        const size_t len = strcspn(cfg, "\r\n");
        snprintf(line, sizeof line, "%.*s", (int)len, cfg);
        cfg += len;
        cfg += strspn(cfg, "\r\n");
        int v, at = 0, levels[BENCH_MAX_LEVELS];
        if (sscanf(line, " ticks = %d", &v) == 1 && v > 0 && v <= 100000) p->ticks = v;
        if (sscanf(line, " msaa = %d", &v) == 1 && (v == 0 || v == 2 || v == 4)) p->msaa = v;
        sscanf(line, " levels = %n", &at);
        const int n = at ? numbers(line + at, levels, BENCH_MAX_LEVELS) : 0;
        if (n) memcpy(p->levels, levels, n * sizeof *levels);
        if (n) p->nlevels = n;
    }
}

// ---- a run ----

void bench_start(Bench *b, const BenchPlan *plan, void (*to)(const char *line)) {
    *b = (Bench){.plan = *plan, .say = to};
    b->pictures = calloc(plan->ticks, sizeof *b->pictures);
}

void bench_end(Bench *b) {
    free(b->pictures);
    b->pictures = NULL;
}

#define BIT(button) (1u << (button))

uint32_t bench_press_through(int tick) {
    if (tick < 100 || tick % 20 >= 2) return 0;
    return tick / 20 % 2 ? BIT(CCB_ACCEPT) | BIT(CCB_JUMP) : BIT(CCB_START);
}

// Walks right and hits, then stands for a while.
static uint32_t fight(int tick) {
    return (tick % 12 < 2 ? BIT(CCB_PUNCH1) : 0) | (tick / 90 % 3 != 2 ? BIT(CCB_RIGHT) : 0);
}

uint32_t bench_buttons(const Bench *b) {
    if (b->state == BENCH_TO_THE_GAME) return bench_press_through(b->tick);
    return b->state == BENCH_PLAYING ? fight(b->tick) : 0;
}

// (A millisecond more on each call in a tick, as in a Wi-Fi game: a script may wait for the clock.)
double bench_time_ms(AsVm *vm) {
    static uint32_t tick, calls;
    if (vm->tick != tick) calls = 0;
    tick = vm->tick;
    return vm->tick * (1000.0 / 30) + calls++;
}

static void go_to(Bench *b, BenchState state) {
    b->state = state;
    b->tick = 0;
}

static void ask_for(AsVm *vm, int level) {
    int found;
    const AsVal change = as_resolve_path(vm, vm->root, "f_ChangeLevel", &found);
    if (!found || change.t != V_OBJ) return;
    char url[64];
    snprintf(url, sizeof url, "../level%d/level%d.swf", level, level);
    AsVal arg = as_strv(as_str(vm, url));
    as_call(vm, change, as_objv(&vm->root->obj), 1, &arg);
}

void bench_tick(Bench *b, AsVm *vm, const char *in) {
    if (b->state == BENCH_PLAYED || b->state == BENCH_DONE) return;
    const int level = b->plan.levels[b->at];
    char file[32];
    snprintf(file, sizeof file, "level%d.swf", level);
    const int there = in && !strcasecmp(in, file);
    b->tick++;
    if (b->state == BENCH_PLAYING) {
        if (!there) b->tick--;   // (its picture isn't the level's any more)
        if (!there || b->tick >= b->plan.ticks) b->state = BENCH_PLAYED;
        return;
    }
    // the level starts on the same luck, however many ticks its files took to read
    if (vm) vm->rand_state = level;
    if (there) {
        b->reached++;
        go_to(b, BENCH_PLAYING);
    } else if (b->tick > GIVE_UP) {
        say(b, "level %d: not reached", level);
        bench_next(b);
    } else if (b->state == BENCH_TO_THE_GAME && in) {   // (only a level and the map lead to another level)
        ask_for(vm, level);
        go_to(b, BENCH_TO_THE_LEVEL);
    }
}

uint64_t bench_due(uint64_t gathered, uint64_t tick) {
    // (Cut to a tick, nothing was ever over: two refreshes of the screen are 33.37 ms, a tick is 33.33,
    // and a clock read some hundredths early made the picture wait for a third.)
    const uint64_t most = tick + tick / 2;
    return gathered > most ? most : gathered;
}

int bench_wants_gpu(const Bench *b) {
    return (b->state == BENCH_PLAYING || b->state == BENCH_PLAYED) && b->tick > b->npictures && b->tick % 100 >= GPU_FROM;
}

void bench_measured(Bench *b, const BenchPicture *p) {
    if ((b->state != BENCH_PLAYING && b->state != BENCH_PLAYED) || b->tick <= b->npictures || !b->pictures) return;
    if (b->npictures < b->plan.ticks) b->pictures[b->npictures++] = *p;
}

void bench_next(Bench *b) {
    b->npictures = 0;
    b->at++;
    go_to(b, b->at < b->plan.nlevels ? BENCH_TO_THE_GAME : BENCH_DONE);
}

// ---- the report ----

static int by_size(const void *a, const void *b) {
    const float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

// One of a picture's times over the level: the pictures that waited for the GPU's only count for it.
static void line_of(const Bench *b, const char *name, size_t field, int gpu, float *ms) {
    int n = 0;
    double sum = 0;
    for (int i = 0; i < b->npictures; i++) {
        const BenchPicture *p = &b->pictures[i];
        if ((p->gpu >= 0) != gpu) continue;
        ms[n] = *(const float *)((const char *)p + field);
        sum += ms[n++];
    }
    if (!n) return;
    qsort(ms, n, sizeof *ms, by_size);
    say(b, "  %-7s avg %.2f median %.2f p95 %.2f max %.2f", name, sum / n, (ms[(n - 1) / 2] + ms[n / 2]) / 2,
        ms[(int)(0.95f * (n - 1))], ms[n - 1]);
}

void bench_report(Bench *b) {
    const int level = b->plan.levels[b->at], n = b->npictures;
    if (n < b->plan.ticks) say(b, "level %d: left after %d of %d ticks, ms (33.33 is the budget):", level, n, b->plan.ticks);
    else say(b, "level %d: %d ticks, ms (33.33 is the budget):", level, n);
    float *ms = malloc((n + 1) * sizeof *ms);
    if (!n || !ms) { free(ms); return; }
    line_of(b, "script", offsetof(BenchPicture, script), 0, ms);
    line_of(b, "gc", offsetof(BenchPicture, gc), 0, ms);
    line_of(b, "list", offsetof(BenchPicture, list), 0, ms);
    line_of(b, "draw", offsetof(BenchPicture, draw), 0, ms);
    line_of(b, "wait", offsetof(BenchPicture, wait), 0, ms);
    line_of(b, "all", offsetof(BenchPicture, all), 0, ms);
    line_of(b, "gpu", offsetof(BenchPicture, gpu), 1, ms);
    free(ms);

    int counted = 0, late = 0, triangles = 0, draws = 0, masks = 0;
    long long actions = 0;
    double took = 0;
    int worst[5], nworst = 0;
    for (int i = 0; i < n; i++) {
        const BenchPicture *p = &b->pictures[i];
        actions += p->actions;
        if (p->triangles > triangles) triangles = p->triangles;
        if (p->draws > draws) draws = p->draws;
        if (p->masks > masks) masks = p->masks;
        if (p->gpu >= 0) continue;
        counted++;
        took += p->all;
        if (p->all <= LATE_MS) continue;
        late++;
        int at = nworst < 5 ? nworst++ : 5;   // the five latest, the latest first
        while (at > 0 && b->pictures[worst[at - 1]].all < p->all) {
            if (at < 5) worst[at] = worst[at - 1];
            at--;
        }
        if (at < 5) worst[at] = i;
    }
    if (took > 0) say(b, "  %.1f pictures a second (30 are all there are)", counted * 1000 / took);
    say(b, "  %d of %d later than %d ms", late, counted, LATE_MS);
    for (int i = 0; i < nworst; i++) {
        const BenchPicture *p = &b->pictures[worst[i]];
        say(b, "    tick %d: %.0f ms: script %.1f gc %.1f list %.1f draw %.1f wait %.1f", worst[i] + 1, p->all, p->script, p->gc,
            p->list, p->draw, p->wait);
    }
    say(b, "  most in a picture: %d triangles, %d draws, %d masks; %d actions a tick", triangles, draws, masks, (int)(actions / n));
}

// ---- how long the screen stands still ----

void bench_stage(Bench *b, const char *name, uint64_t now) {
    if (!strcmp(b->stage, name)) return;
    if (b->stage[0])
        say(b, "%s: %.1f s, %d pictures, the longest still %d ms", b->stage, (now - b->stage_from) / 1e6, b->stage_pictures,
            (int)(b->longest / 1000));
    snprintf(b->stage, sizeof b->stage, "%s", name);
    b->stage_from = now;
    b->longest = 0;
    b->stage_pictures = 0;
}

void bench_shown(Bench *b, uint64_t now) {
    const uint64_t still = now - b->last_shown;
    b->last_shown = now;
    b->stage_pictures++;
    if (still > b->longest) b->longest = still;
    if (still >= STANDS_STILL)
        say(b, "  at %.1f s: nothing new on the screen for %d ms (%s)", (now - still) / 1e6, (int)(still / 1000), b->stage);
}

// ---- what a part of the picture takes ----

const char *const bench_way_names[BENCH_WAYS] = {
    "all of it", "without the pictures", "without the small shapes", "without the large shapes", "with nothing filled", "nothing",
};

float bench_share(const DrawItem *it) {
    const float *box = it->mesh->bounds;
    float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
    for (int i = 0; i < 4; i++) {
        const float bx = box[i & 1 ? 2 : 0], by = box[i & 2 ? 3 : 1];
        const float x = it->m.a * bx + it->m.c * by + it->m.tx, y = it->m.b * bx + it->m.d * by + it->m.ty;
        x0 = fminf(x0, x), x1 = fmaxf(x1, x);
        y0 = fminf(y0, y), y1 = fmaxf(y1, y);
    }
    const float w = fminf(x1, SCREEN_W) - fmaxf(x0, 0), h = fminf(y1, SCREEN_H) - fmaxf(y0, 0);
    return w > 0 && h > 0 ? w * h / (SCREEN_W * SCREEN_H) : 0;
}

int bench_leaves_out(BenchWay way, const DrawItem *it, int is_mask) {
    if (way == BENCH_NOTHING) return 1;
    if (is_mask) return 0;   // what is under it would go too
    switch (way) {
        case BENCH_NO_PICTURES: return it->bf != NULL;
        case BENCH_NO_SMALL: return !it->bf && bench_share(it) < LARGE;
        case BENCH_NO_LARGE: return !it->bf && bench_share(it) >= LARGE;
        default: return 0;
    }
}
