// Which button does what: accept and back as the console has them (Circle accepts on a Japanese
// one), Settings' Block / Magic row, and the frames-a-second counter.
//
// buttons_test [folder with the game's game/ and levels/]
#include <stdio.h>
#include <string.h>

#include "../src/cc_buttons.h"
#include "../src/cc_host.h"
#include "../src/fps.h"
#include "../src/help_book.h"
#include "../src/hostfont.h"
#include "../src/render.h"
#include "../src/swf.h"

static int g_failed;

static void check(const char *what, int ok) {
    if (!ok) g_failed++;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

// cc_bind's numbers
enum { SQUARE, TRIANGLE, CROSS, CIRCLE, L, R };
#define HELD(button) (1u << (button))
#define DOES(action) (1u << (action))

static void accept_and_back(void) {
    cc_bind_reset();
    cc_circle_accepts = 0;
    check("Cross accepts and jumps", cc_pad_actions(HELD(CROSS), 0) == (DOES(CCB_ACCEPT) | DOES(CCB_JUMP)));
    check("Circle goes back and uses the item",
          cc_pad_actions(HELD(CIRCLE), 0) == (DOES(CCB_BACK) | DOES(CCB_PROJECTILE)));
    cc_circle_accepts = 1;
    check("a Japanese console: Circle accepts, and still uses the item",
          cc_pad_actions(HELD(CIRCLE), 0) == (DOES(CCB_ACCEPT) | DOES(CCB_PROJECTILE)));
    check("Cross goes back, and still jumps", cc_pad_actions(HELD(CROSS), 0) == (DOES(CCB_BACK) | DOES(CCB_JUMP)));
    check("the other buttons are the same",
          cc_pad_actions(HELD(SQUARE) | HELD(TRIANGLE) | HELD(L) | HELD(R), 0) ==
              (DOES(CCB_PUNCH1) | DOES(CCB_PUNCH2) | DOES(CCB_SHIELD) | DOES(CCB_MAGIC)));
    cc_circle_accepts = 0;
}

// The map's scripts take the jump button for accept, so there it is whichever button accepts.
static void on_the_map(void) {
    cc_bind_reset();
    for (int circle = 0; circle < 2; circle++) {
        cc_circle_accepts = circle;
        uint32_t yes = cc_pad_actions(HELD(cc_accept_button()), 1), no = cc_pad_actions(HELD(cc_back_button()), 1);
        check(circle ? "the map: Circle enters a level" : "the map: Cross enters a level",
              (yes & DOES(CCB_ACCEPT)) && (yes & DOES(CCB_JUMP)) && !(yes & DOES(CCB_BACK)));
        check(circle ? "the map: Cross only goes back" : "the map: Circle only goes back",
              (no & DOES(CCB_BACK)) && !(no & (DOES(CCB_JUMP) | DOES(CCB_ACCEPT))));
    }
    cc_circle_accepts = 0;
    cc_bind[CC_ACT_JUMP] = SQUARE;
    cc_bind[CC_ACT_LIGHT] = CROSS;
    check("the map: accept stays with Cross when the jump was moved to Square",
          (cc_pad_actions(HELD(CROSS), 1) & DOES(CCB_JUMP)) && !(cc_pad_actions(HELD(SQUARE), 1) & DOES(CCB_JUMP)));
    check("in a level the jump is where the player put it", cc_pad_actions(HELD(SQUARE), 0) == DOES(CCB_JUMP));
    cc_bind_reset();
}

// The prompt icons' frames: 1 Square, 2 Triangle, 3 Cross, 4 Circle, 5 L, 6 R.
static void prompts(void) {
    cc_bind_reset();
    cc_circle_accepts = 0;
    check("prompts: accept is Cross, back is Circle", cc_button_frame(16) == 3 && cc_button_frame(17) == 4);
    cc_circle_accepts = 1;
    check("prompts, Japanese: accept is Circle, back is Cross", cc_button_frame(16) == 4 && cc_button_frame(17) == 3);
    check("prompts, Japanese: jump is Cross, the item Circle", cc_button_frame(3) == 3 && cc_button_frame(4) == 4);
    cc_circle_accepts = 0;
}

static HelpBook settings(int row) {
    HelpBook hb;
    help_book_open(&hb, HB_SETTINGS, 5, 5, 0, -1);
    hb.row = row;
    return hb;
}

static void block_and_magic(void) {
    int sound;
    cc_bind_reset();
    HelpBook hb = settings(HB_ROW_SHOULDERS);
    help_book_update(&hb, HB_RIGHT, 0.016f, &sound);
    check("Block / Magic: right puts block on R and magic on L",
          cc_bind[CC_ACT_BLOCK] == R && cc_bind[CC_ACT_MAGIC] == L && hb.changed && sound == 0);
    check("the game's buttons follow", cc_pad_actions(HELD(L), 0) == DOES(CCB_MAGIC) &&
                                           cc_pad_actions(HELD(R), 0) == DOES(CCB_SHIELD));
    check("and its prompts", cc_button_frame(5) == 6 && cc_button_frame(6) == 5);
    check("nothing else moved", cc_bind[CC_ACT_LIGHT] == SQUARE && cc_bind[CC_ACT_HEAVY] == TRIANGLE &&
                                    cc_bind[CC_ACT_JUMP] == CROSS && cc_bind[CC_ACT_ITEM] == CIRCLE);
    help_book_update(&hb, HB_LEFT, 0.016f, &sound);
    check("left puts them back", cc_bind_is_default());

    int seen = 0;   // down from the top goes through every row and comes round
    hb = settings(HB_ROW_MUSIC);
    for (int i = 0; i < 16 && (!i || hb.row != HB_ROW_MUSIC); i++) {
        seen |= 1 << hb.row;
        help_book_update(&hb, HB_DOWN, 0.016f, &sound);
    }
    check("the row is one of the page's", seen >> HB_ROW_SHOULDERS & 1 && !(seen >> HB_ROW_FRESH & 1));
    check("the other rows still set their own", (hb = settings(HB_ROW_ITEM_SWITCH),
                                                 help_book_update(&hb, HB_RIGHT, 0.016f, &sound),
                                                 hb.item_switch == HB_SWITCH_FRONT && cc_bind_is_default()));
}

static int count_for(FpsCount *f, uint64_t *now, int pictures, uint64_t apart) {
    int shown = -1;
    for (int i = 0; i < pictures; i++) shown = fps_count(f, *now += apart);
    return shown;
}

static void frames_a_second(void) {
    FpsCount f = {0};
    uint64_t now = 123456789;
    check("no number before the first second is over", count_for(&f, &now, 20, 33333) < 0);
    check("30 a second", count_for(&f, &now, 60, 33333) == 30);
    check("60 a second", count_for(&f, &now, 180, 16667) == 60);
    check("24 a second", count_for(&f, &now, 72, 41667) == 24);
}

// All You Can Quaff's own prompts are button clips and not icons: its "Press" to join and its way
// back are menus', the slam is the jump button.
static const char *placed(const Movie *m, int cid, int frame) {
    const Sprite *s = m->chars[cid].ptr;
    for (int i = 0; i < s->frames[frame].count; i++) {
        const Character *c = &m->chars[s->frames[frame].places[i].cid];
        const char *name = c->export ? m->names[c->export] : "";
        if (!strcmp(name, "Abutton") || !strcmp(name, "Bbutton")) return name;
    }
    return "";
}

static void quaff(const char *game) {
    char path[512], err[256];
    snprintf(path, sizeof path, "%s/game/quoff.swf", game);
    Movie *m = swf_load(path, err, sizeof err);
    if (!m) { printf("(no %s: left out)\n", path); return; }
    enum { JOIN = 429, BACK = 274, SLAM = 703 };
    cc_circle_accepts = 0;
    cc_buttons_menu_roles(m);
    check("Quaff: Cross joins, Circle goes back", !strcmp(placed(m, JOIN, 0), "Abutton") &&
                                                      !strcmp(placed(m, BACK, 1), "Bbutton"));
    cc_circle_accepts = 1;
    cc_buttons_menu_roles(m);
    check("Quaff, Japanese: Circle joins, Cross goes back", !strcmp(placed(m, JOIN, 0), "Bbutton") &&
                                                                !strcmp(placed(m, BACK, 1), "Abutton"));
    check("Quaff, Japanese: the slam is still Cross", !strcmp(placed(m, SLAM, 0), "Abutton"));
    cc_circle_accepts = 0;
    swf_free(m);
}

// The counter is the last text of every picture. Glyphs not in the GPU's own memory are copied for
// each picture to memory that the next one writes again, maybe before it's drawn: the counter's
// letters then came out in the game's own texts ("Press to join" said "12 FP S12 FPS").
static uint8_t g_block[4096];
static size_t g_block_used;
static void *block_alloc(size_t bytes, void *ctx) {
    if (*(int *)ctx || bytes > sizeof g_block) return NULL;
    g_block_used = bytes;
    return g_block;
}

static void glyphs_in_gpu_memory(void) {
    enum { GLYPHS = 300 };   // more than Latin-1: the Ukrainian letters are after it
    static HostGlyph all[GLYPHS];
    static HostFont font = {.glyphs = all, .nglyphs = GLYPHS};
    static float xy[2][12], uv[2][12];
    static const int LETTER[2] = {'A', GLYPHS - 1};
    for (int c = 0; c < GLYPHS; c++) all[c].code = c;   // no picture, only a width, as a space
    for (int k = 0; k < 2; k++) {
        Mesh *m = &font.glyphs[LETTER[k]].box.mesh;
        for (int i = 0; i < 12; i++) { xy[k][i] = 100 * k + i; uv[k][i] = (10 * k + i) / 64.0f; }
        m->nverts = 6;
        m->xy = xy[k];
        m->uv = uv[k];
    }
    int full = 1;
    check("no memory for the glyphs: said so, and they stay as they were",
          !hostfont_upload(&font, block_alloc, &full) && !font.glyphs['A'].box.mesh.gpu);
    full = 0;
    check("the font's glyphs go to the GPU's memory",
          hostfont_upload(&font, block_alloc, &full) && g_block_used == 12 * sizeof(TexVertex));
    int same = 1;
    for (int k = 0; k < 2; k++) {
        const TexVertex *v = font.glyphs[LETTER[k]].box.mesh.gpu;
        for (int i = 0; i < 6; i++)
            same &= v && v[i].x == xy[k][i * 2] && v[i].y == xy[k][i * 2 + 1] && v[i].u == uv[k][i * 2] &&
                    v[i].v == uv[k][i * 2 + 1];
    }
    check("each glyph has its own corners there, the last one too", same);
    check("a space has none", !font.glyphs[' '].box.mesh.gpu);
}

// The game itself (hosttest beside this test) up to character select, one button pressed there: did
// player 1 join? Its "Press (button) to join" takes the jump button, whichever the console accepts with.
static int joins(const char *hosttest, const char *game, const char *env, int button) {
    char cmd[1600], line[1024];
    snprintf(cmd, sizeof cmd,
             "%s CC_PAD=200:%d AS_TRACE_EVERY=239 AS_PRINT=hud1.active CC_SNAP_FROM=9999 "
             "'%s' --as '%s' MAIN.swf '%s_join' 240 2>&1; rm -f '%s_join'*.ppm",
             env, button, hosttest, game, hosttest, hosttest);
    FILE *p = popen(cmd, "r");
    int joined = -1;   // -1: the screen wasn't there
    while (p && fgets(line, sizeof line, p)) {
        const char *t = strstr(line, "[trace 239] ");
        if (t) joined = !strncmp(t + 12, "true", 4) ? 1 : t[12] == '-' ? -1 : 0;
    }
    if (p) pclose(p);
    return joined;
}

static void character_select(const char *self, const char *game) {
    char host[512];
    const char *slash = strrchr(self, '/');
    snprintf(host, sizeof host, "%.*shosttest", slash ? (int)(slash + 1 - self) : 0, self);
    check("character select: Cross joins", joins(host, game, "", CROSS) == 1);
    check("character select: Circle doesn't", joins(host, game, "", CIRCLE) == 0);
    check("character select, Japanese: Circle joins", joins(host, game, "CC_CIRCLE=1", CIRCLE) == 1);
    check("character select, Japanese: Cross doesn't", joins(host, game, "CC_CIRCLE=1", CROSS) == 0);
}

int main(int argc, char **argv) {
    accept_and_back();
    on_the_map();
    prompts();
    block_and_magic();
    frames_a_second();
    glyphs_in_gpu_memory();
    if (argc > 1) {
        quaff(argv[1]);
        character_select(argv[0], argv[1]);
    } else printf("(without GAME_DIR the game's own files aren't looked at)\n");
    printf(g_failed ? "%d failed\n" : "all passed\n", g_failed);
    return g_failed != 0;
}
