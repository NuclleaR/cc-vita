// CC Bench: its plan, its report, and that it gets from the menus to the levels and plays them the
// same way every time.
//
// bench_test [GAME_DIR]    (without it only what needs no game files)
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "../src/as.h"
#include "../src/as_render.h"
#include "../src/bench.h"
#include "../src/cc_host.h"
#include "../src/picture_size.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

static char g_said[16384];
static void say(const char *line) {
    size_t n = strlen(g_said);
    snprintf(g_said + n, sizeof g_said - n, "%s\n", line);
}
static int said(const char *what) { return strstr(g_said, what) != NULL; }

// ---- the plan ----

static void the_plan(void) {
    BenchPlan p;
    bench_plan(&p, NULL);
    check("without bench.cfg: 11, 9 and 7, 900 ticks each, smooth as the game",
          p.ticks == 900 && p.msaa == 4 && p.nlevels == 3 && p.levels[0] == 11 && p.levels[1] == 9 && p.levels[2] == 7);
    bench_plan(&p, "ticks = 300\r\nlevels = 20 7\r\nmsaa = 0\r\n");
    check("bench.cfg says others", p.ticks == 300 && p.msaa == 0 && p.nlevels == 2 && p.levels[0] == 20 && p.levels[1] == 7);
    bench_plan(&p, "levels = 5");
    check("what it leaves out stays", p.ticks == 900 && p.msaa == 4 && p.nlevels == 1 && p.levels[0] == 5);
    bench_plan(&p, "ticks = -4\nmsaa = 3\nlevels = x\nhello\n");
    check("what makes no sense isn't taken", p.ticks == 900 && p.msaa == 4 && p.nlevels == 3);
    char many[512] = "levels =";
    for (int i = 0; i < 60; i++) strcat(many, " 9");
    bench_plan(&p, many);
    check("more levels than there is room for", p.nlevels == BENCH_MAX_LEVELS);
}

// ---- the report ----

static void the_report(void) {
    BenchPlan p;
    bench_plan(&p, "ticks = 100\nlevels = 3\n");
    Bench b;
    bench_start(&b, &p, say);
    b.state = BENCH_PLAYING;
    int asked = 0;
    for (int i = 1; i <= 100; i++) {
        bench_tick(&b, NULL, "LEVEL3.swf");
        const int gpu = bench_wants_gpu(&b);
        asked += gpu;
        BenchPicture pic = {.script = i, .list = 2, .draw = 3, .wait = 4, .all = gpu ? 5000 : i == 57 ? 80 : 33,
                            .gpu = gpu ? 21.5f : -1, .actions = 1000, .triangles = 100 * i, .draws = i, .masks = 1};
        bench_measured(&b, &pic);
    }
    check("the level is over after its ticks", b.state == BENCH_PLAYED && b.npictures == 100);
    check("the GPU is measured in one picture of ten", asked == 10);
    g_said[0] = 0;
    bench_report(&b);
    check("the report names the level", said("level 3: 100 ticks"));
    check("each part has its middle and its worst", said("script") && said("median 45.50") && said("max 100.00"));
    check("the GPU's time is there", said("gpu") && said("median 21.50"));
    check("pictures that waited for the GPU's time don't count", !said("5000"));
    check("late pictures are counted, the worst one is named", said("1 of 90 later than 50 ms") && said("tick 57: 80 ms"));
    check("how many pictures a second", said("29.8 pictures a second"));   // 90 of them in 89 x 33 + 80 ms
    check("the most in a picture", said("10000 triangles") && said("100 draws"));
    bench_next(&b);
    check("after the last level it is done", b.state == BENCH_DONE && bench_buttons(&b) == 0);
    bench_end(&b);
}

// a level that ends by itself (the knight died): what there is gets reported, the next one is asked for
static void a_level_left(void) {
    BenchPlan p;
    bench_plan(&p, "ticks = 100\nlevels = 3 4\n");
    Bench b;
    bench_start(&b, &p, say);
    b.state = BENCH_PLAYING;
    g_said[0] = 0;
    for (int i = 0; i < 12; i++) {
        bench_tick(&b, NULL, i < 10 ? "level3.swf" : NULL);
        bench_measured(&b, &(BenchPicture){.script = 1, .all = 33, .gpu = -1});
        if (b.state != BENCH_PLAYING) break;
    }
    check("a level left early is over", b.state == BENCH_PLAYED && b.npictures == 10);
    bench_report(&b);
    check("and the report says so", said("left after 10 of 100 ticks"));
    bench_next(&b);
    check("then comes the next", b.state == BENCH_TO_THE_GAME && b.plan.levels[b.at] == 4 && b.npictures == 0);
    bench_end(&b);
}

static void standing_still(void) {
    BenchPlan p;
    bench_plan(&p, NULL);
    Bench b;
    bench_start(&b, &p, say);
    g_said[0] = 0;
    bench_stage(&b, "start", 0);
    bench_shown(&b, 9000000);
    bench_stage(&b, "title", 9000000);
    for (int i = 1; i <= 60; i++) bench_shown(&b, 9000000 + i * 33333);
    bench_stage(&b, "title", 11000000);
    check("the same place again says nothing", !said("title: "));
    bench_shown(&b, 9000000 + 60 * 33333 + 1500000);
    bench_stage(&b, "level 1", 12600000);
    check("a screen that stands still is said at once", said("nothing new on the screen for 9000 ms") &&
                                                           said("nothing new on the screen for 1500 ms"));
    check("each place says how long it took", said("start: 9.0 s, 1 pictures") && said("title: 3.6 s, 61 pictures"));
    bench_end(&b);
}

// The game's loop on a Vita with nothing to do: it looks at the clock after each refresh of the screen,
// some hundredths of a millisecond late, and plays a tick when one is due.
static void in_step(void) {
    enum { REFRESH = 16683, TICK = 1000000 / 30 };   // microseconds: 59.94 a second
    uint64_t gathered = 0, before = 0, shown = 0;
    uint32_t luck = 1;
    int ticks = 0, late = 0, most = 0;
    for (int i = 1; ticks < 900; i++) {
        luck = luck * 1103515245 + 12345;
        const uint64_t now = (uint64_t)i * REFRESH + (luck >> 16) % 80 + (i > 600 ? 200000 : 0);   // one takes 200 ms
        gathered = bench_due(gathered + now - before, TICK);
        before = now;
        int here = 0;
        for (; gathered >= TICK; gathered -= TICK) here++;
        if (here > most) most = here;
        if (!here) continue;
        ticks += here;
        late += shown && now - shown > 45000;
        shown = now;
    }
    printf("      %d of 900 ticks late\n", late);
    check("with nothing to do a tick comes every second refresh", late <= 2);
    check("and after a slow picture there is one tick, not two", most == 1);
}

// ---- the parts of a picture ----

static void the_parts(void) {
    Mesh small = {.nverts = 3, .bounds = {0, 0, 2000, 1000}}, large = {.nverts = 3, .bounds = {-1000, 0, 19200, 10880}};
    BitmapFill fill = {0};
    const Mat m = {0.05f, 0, 0, 0.05f, 0, 0};   // twips to points
    const DrawItem s = {.mesh = &small, .m = m}, l = {.mesh = &large, .m = m}, pic = {.mesh = &small, .m = m, .bf = &fill};
    check("a box's part of the screen", fabsf(bench_share(&s) - 100 * 50 / (960.f * 544)) < 1e-4f && bench_share(&l) == 1);
    DrawItem away = s;
    away.m.tx = 2000;
    check("nothing of it off the screen", bench_share(&away) == 0);
    check("all of it leaves nothing out", !bench_leaves_out(BENCH_ALL, &s, 0) && !bench_leaves_out(BENCH_ALL, &pic, 0));
    check("without the pictures", bench_leaves_out(BENCH_NO_PICTURES, &pic, 0) && !bench_leaves_out(BENCH_NO_PICTURES, &l, 0));
    check("without the small shapes", bench_leaves_out(BENCH_NO_SMALL, &s, 0) && !bench_leaves_out(BENCH_NO_SMALL, &l, 0) &&
                                          !bench_leaves_out(BENCH_NO_SMALL, &pic, 0));
    check("without the large shapes", bench_leaves_out(BENCH_NO_LARGE, &l, 0) && !bench_leaves_out(BENCH_NO_LARGE, &s, 0));
    check("a mask stays: what it covers would go too", !bench_leaves_out(BENCH_NO_LARGE, &l, 1));
    check("nothing is nothing", bench_leaves_out(BENCH_NOTHING, &l, 1));
}

// ---- in the game ----

static char g_dir[512];
static struct { char name[256]; Movie *m; } g_cache[128];
static int g_ncache;

static Movie *load(AsVm *vm, const char *url) {
    (void)vm;
    const char *base = strrchr(url, '/');
    base = base ? base + 1 : url;
    for (int i = 0; i < g_ncache; i++)
        if (!strcasecmp(g_cache[i].name, base)) return g_cache[i].m;
    for (int lvl = 0; lvl < 2; lvl++) {
        char dir[600];
        snprintf(dir, sizeof dir, "%s/%s", g_dir, lvl ? "levels" : "game");
        DIR *d = opendir(dir);
        for (struct dirent *e; d && (e = readdir(d));) {
            if (strcasecmp(e->d_name, base)) continue;
            char path[1200], err[256];
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            Movie *m = swf_load(path, err, sizeof err);
            if (m) {
                m->is_level = lvl;
                cc_repair_level(m);
                if (g_ncache < 128) {
                    snprintf(g_cache[g_ncache].name, sizeof g_cache[0].name, "%s", e->d_name);
                    g_cache[g_ncache++].m = m;
                }
            }
            closedir(d);
            return m;
        }
        if (d) closedir(d);
    }
    return NULL;
}

static AsMc *clip(AsVm *vm, const char *path) {
    int found;
    AsVal v = as_resolve_path(vm, vm->root, path, &found);
    return found && v.t == V_OBJ && v.o->type == OBJ_MC ? (AsMc *)v.o : NULL;
}

static const char *where(AsVm *vm) {
    AsMc *loader = clip(vm, "loader");
    if (!loader || cc_loading_busy(vm)) return NULL;
    for (int i = 0; i < g_ncache; i++)
        if (g_cache[i].m == loader->movie)
            return clip(vm, "loader.game.game") || !strcasecmp(g_cache[i].name, "map.swf") ? g_cache[i].name : NULL;
    return NULL;
}

typedef struct { int ticks, reached, knight, fell_short; uint64_t drawn; long long actions, triangles; } Outcome;

// the console reads a file in the background, some ticks long
static int g_reading;   // how many
static int slow_card(AsVm *vm, const char *url) {
    static char file[128];
    static uint32_t since;
    if (strcmp(file, url)) {
        snprintf(file, sizeof file, "%s", url);
        since = vm->tick;
    }
    if (vm->tick - since < (uint32_t)g_reading) return 1;
    file[0] = 0;
    return 0;
}

static Outcome play(const char *cfg, int reading) {
    Outcome o = {0};
    g_reading = reading;
    BenchPlan p;
    bench_plan(&p, cfg);
    Bench b;
    bench_start(&b, &p, say);
    Movie *start = load(NULL, "MAIN.swf");
    if (!start) return o;
    AsVm *vm = as_new(load);
    vm->rand_state = 1;
    vm->time_ms = bench_time_ms;
    vm->prefetch = slow_card;
    cc_host_init(vm);
    as_render_init(vm);
    vm->root = as_mc_new(vm, start, &start->root, NULL, 0);
    cc_loading_attach(vm);
    static DrawList dl;
    o.drawn = 1469598103934665603u;
    while (b.state != BENCH_DONE && o.ticks < 20000) {
        memset(cc_keys, 0, sizeof cc_keys);
        cc_port_keys(1, bench_buttons(&b));
        const long long before = vm->ops;
        as_tick(vm);
        as_gc(vm);
        o.ticks++;
        bench_tick(&b, vm, where(vm));
        if (b.state == BENCH_PLAYING || b.state == BENCH_PLAYED) {
            render_begin(&dl);
            dl.view[2] = 960;
            dl.view[3] = 544;
            const float k = 960.0f / start->stage_w;   // as main.c
            as_render_mc(vm->root, (Mat){k / 20, 0, 0, k / 20, 0, 0}, CX_IDENTITY, &dl);
            pictures_drawn(&dl);
            for (int i = 0; i < dl.n; i++)
                for (size_t c = 0; c < sizeof(Mat); c++)
                    o.drawn = (o.drawn ^ ((const uint8_t *)&dl.items[i].m)[c]) * 1099511628211u;
            o.actions += vm->ops - before;
            o.triangles += dl.stats.triangles;
            bench_measured(&b, &(BenchPicture){.gpu = -1, .actions = vm->ops - before, .triangles = dl.stats.triangles,
                                               .draws = dl.stats.draws, .masks = dl.stats.masks});
        }
        if (b.state == BENCH_PLAYED) {
            o.knight += clip(vm, "loader.game.game.p1") != NULL;
            o.fell_short += b.npictures < p.ticks;
            bench_report(&b);
            bench_next(&b);
        }
    }
    o.reached = b.reached;
    bench_end(&b);
    as_free(vm);
    return o;
}

// the points of a sky, across and down
static int sky_is(const char *file, int w, int h) {
    const Movie *m = load(NULL, file);
    for (int id = 0; m && id < 65536; id++) {
        const Shape *s = m->chars[id].type == CHAR_SHAPE ? m->chars[id].ptr : NULL;
        if (!s || !s->picture || s->picture->w < 256) continue;
        printf("      %s: %d x %d\n", file, s->picture->w, s->picture->h);
        return s->picture->w == w && s->picture->h == h;
    }
    return 0;
}

static void in_the_game(const char *dir) {
    snprintf(g_dir, sizeof g_dir, "%s", dir);
    g_said[0] = 0;
    check("the sky of levels 11 and 7 is large", sky_is("sky1.swf", 1024, 1024));
    const Outcome a = play("ticks = 120\nlevels = 11 9\n", 0);
    printf("%s      %d ticks in all, %lld actions\n", g_said, a.ticks, a.actions);
    check("from the menus to level 11, and from there to level 9", a.reached == 2 && said("level 11: 120 ticks") &&
                                                                       said("level 9: 120 ticks"));
    check("with a knight in them", a.knight == 2);
    check("and to the end of their ticks", !a.fell_short);
    check("in level 11 it is made an eighth of that (picture_size.h)", sky_is("sky1.swf", 512, 256));
    check("level 9's is as fine as the screen: it stays", sky_is("sky2.swf", 1022, 512));
    const Outcome again = play("ticks = 120\nlevels = 11 9\n", 0);
    check("the same way every time", again.ticks == a.ticks && again.actions == a.actions && again.drawn == a.drawn);
    const Outcome slow = play("ticks = 120\nlevels = 11 9\n", 7), slower = play("ticks = 120\nlevels = 11 9\n", 23);
    printf("      with a slow card: %d and %d ticks in all, %lld and %lld actions; triangles %lld, %lld and %lld\n", slow.ticks,
           slower.ticks, slow.actions, slower.actions, a.triangles, slow.triangles, slower.triangles);
    check("however long the files take to read", slow.ticks > a.ticks && slower.ticks > slow.ticks &&
                                                     slow.actions == a.actions && slower.actions == a.actions);
    check("and as much is drawn (moving scenery may be elsewhere)", llabs(slow.triangles - a.triangles) < a.triangles / 1000 &&
                                                                        llabs(slower.triangles - a.triangles) < a.triangles / 1000);
    const Outcome whole = play(NULL, 0);
    check("what it plays without bench.cfg, to the end", whole.reached == 3 && whole.knight == 3 && !whole.fell_short);
}

int main(int argc, char **argv) {
    the_plan();
    the_report();
    a_level_left();
    standing_still();
    in_step();
    the_parts();
    if (argc > 1) in_the_game(argv[1]);
    if (g_failed) printf("%d failed\n", g_failed);
    else printf("all good\n");
    return g_failed != 0;
}
