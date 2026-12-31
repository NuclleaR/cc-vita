// The pause menu castle.exe draws (its PauseMenu, 2012 build) on a stage of 848x480: the
// title at the top, the lines under it (the original has them small, 30 apart), the button
// prompts at the bottom, the chosen line pulsing yellow and flashing when picked, each page
// fading in and out in a fifth of a second. Online-only lines (Download Content,
// Leaderboards, Players) are left out. The words are the game's English ones, or the
// translation's (strtab.h); the art is PAUSE.swf's.
#include "pause_menu.h"
#include "as_render.h"
#include "cc_host.h"
#include "help_book.h"
#include "strtab.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define STAGE_W 848.0f
#define STAGE_H 480.0f

// The sizes of the words, for the font's 20 pixels. The original's (1.25, 0.84 and 0.7) are for a
// television: on the Vita's screen the lines were hard to read.
#define TITLE_TEXT 1.9f
#define LINE_TEXT 1.5f
#define PROMPT_TEXT 1.25f

float pause_menu_text_scale = 1;

enum { A_NONE, A_BACK, A_RESUME, A_HELP, A_INFO, A_MAP, A_EXIT, A_ACHIEVEMENTS, A_NO, A_YES, A_HOWTO, A_CONTROLS,
       A_SETTINGS };
typedef struct { const char *key, *text; int act; } Line;   // the text's key (strtab.h) and the English one;
                                                            // act A_NONE: not selectable

static const char *say(const Line *l) { return l->key ? strtab_say(l->key, l->text) : l->text; }

static int page_lines(const PauseMenu *pm, const char **title, const Line **lines) {
    static const Line resume = {"pause.resume", "Resume Game", A_RESUME}, help = {"pause.help", "Help & Options", A_HELP},
                      info = {"pause.info", "Information", A_INFO}, map = {"pause.map", "Exit To Map", A_MAP},
                      leave = {"pause.exit", "Exit to Main Menu", A_EXIT}, no = {"pause.no", "No", A_NO},
                      yes = {"pause.yes", "Yes", A_YES}, lose1 = {"pause.lose1", "You will lose any", 0},
                      lose2 = {"pause.lose2", "unsaved progress", 0}, paused = {"pause.title", "Paused", 0}, empty = {NULL, "", 0};
    static Line shown[7];   // the page asked for last
    int n = 0;
    *title = NULL;
    *lines = shown;
    if (pm->page == PG_HELP) {   // the executable's list (its Credits line is left out for now)
        *title = say(&help);
        shown[n++] = (Line){"help.title.howto", "How to Play", A_HOWTO};
        shown[n++] = (Line){"help.title.controls", "Controls", A_CONTROLS};
        shown[n++] = (Line){"help.title.settings", "Settings", A_SETTINGS};
    } else if (pm->page == PG_MAIN) {
        *title = say(&paused);
        shown[n++] = resume;
        shown[n++] = help;
        shown[n++] = info;
        if (!pm->on_map) shown[n++] = map;
        shown[n++] = leave;
    } else if (pm->page == PG_INFO) {
        *title = say(&info);
        shown[n++] = (Line){"help.title.achievements", "Achievements", A_ACHIEVEMENTS};
    } else if (pm->page == PG_CONFIRM) {
        // page 3 of the original: the question, No, Yes, and the warning
        shown[n++] = pm->confirm ? (Line){"pause.quit1", "Are you sure you wish", 0} : (Line){"pause.sure", "Are You Sure?", 0};
        shown[n++] = pm->confirm ? (Line){"pause.quit2", "to exit this game?", 0} : empty;
        shown[n++] = no;
        shown[n++] = yes;
        shown[n++] = empty;
        shown[n++] = lose1;
        shown[n++] = lose2;
    }
    return n;
}

static void go(PauseMenu *pm, int page, int sel) {
    pm->page = page;
    pm->sel = sel;
    pm->fade = 1;
    pm->alpha = 0;
    pm->act = A_NONE;
    pm->flash = 0;
}

void pause_menu_open(PauseMenu *pm, int on_map) {
    float clock = pm->clock;
    memset(pm, 0, sizeof *pm);
    pm->clock = clock;   // the helmets drift on from where they were
    pm->on_map = on_map;
    go(pm, PG_MAIN, 0);
}

void pause_menu_open_help(PauseMenu *pm) {
    pause_menu_open(pm, 0);
    pm->help_only = 1;
    go(pm, PG_HELP, 0);
}

void pause_menu_book_closed(PauseMenu *pm) {
    if (pm->book == HB_ACHIEVEMENTS) go(pm, PG_INFO, 0);
    else go(pm, PG_HELP, pm->book);
}

// what the chosen line (or Back) does once the page has faded out
static int run(PauseMenu *pm, int act) {
    switch (act) {
    case A_BACK:
        if (pm->page == PG_INFO) { go(pm, PG_MAIN, 2); return PM_OPEN; }
        if (pm->page == PG_HELP) {
            if (pm->help_only) return PM_RESUME;   // from the title: straight back to it
            go(pm, PG_MAIN, 1);
            return PM_OPEN;
        }
        if (pm->page == PG_CONFIRM) { go(pm, PG_MAIN, pm->confirm ? 4 - pm->on_map : 3); return PM_OPEN; }
        return PM_RESUME;   // Back on the menu itself
    case A_RESUME: return PM_RESUME;
    case A_HELP: go(pm, PG_HELP, 0); return PM_OPEN;
    case A_HOWTO: case A_CONTROLS: case A_SETTINGS:
        // the app shows the book (help_book.c) until it closes, then calls pause_menu_book_closed
        pm->book = act == A_HOWTO ? HB_HOWTO : act == A_CONTROLS ? HB_CONTROLS : HB_SETTINGS;
        pm->book_new = 1;
        go(pm, PG_BOOK, 0);
        pm->fade = 0;
        pm->alpha = 1;
        return PM_OPEN;
    case A_INFO: go(pm, PG_INFO, 0); return PM_OPEN;
    case A_ACHIEVEMENTS:   // shown by the app like the help books, in the same style
        pm->book = HB_ACHIEVEMENTS;
        pm->book_new = 1;
        go(pm, PG_BOOK, 0);
        pm->fade = 0;
        pm->alpha = 1;
        return PM_OPEN;
    case A_MAP: pm->confirm = 0; go(pm, PG_CONFIRM, 2); return PM_OPEN;
    case A_EXIT: pm->confirm = 1; go(pm, PG_CONFIRM, 2); return PM_OPEN;
    case A_NO: go(pm, PG_MAIN, pm->confirm ? 4 - pm->on_map : 3); return PM_OPEN;
    case A_YES: return pm->confirm ? PM_TO_TITLE : PM_TO_MAP;
    }
    return PM_OPEN;
}

int pause_menu_update(PauseMenu *pm, unsigned pressed, float dt, int *sound) {
    *sound = -1;
    pm->clock += dt * 30;
    pm->time += dt;
    if (pm->page == PG_BOOK) return PM_OPEN;   // the app's help book has the buttons
    if (pm->page == PG_CONTROLS || pm->page == PG_ACHIEVEMENTS) {   // the books: any button goes back
        if (pressed & (PM_ACCEPT | PM_BACK)) {
            *sound = 1;
            go(pm, pm->back_page, pm->back_page == PG_MAIN ? 1 : 0);
        }
        return PM_OPEN;
    }
    const char *title;
    const Line *lines;
    int n = page_lines(pm, &title, &lines);
    if (pm->flash > 0) {   // the chosen line flashes, then the page fades out
        pm->flash_on = !pm->flash_on;
        pm->flash -= dt;
        if (pm->flash <= 0) { pm->flash = 0; pm->fade = -1; }
    } else if (pm->fade == 0) {
        if (pressed & PM_ACCEPT) {
            *sound = 1;
            pm->act = lines[pm->sel].act;
            pm->flash = 0.2f;
            pm->flash_on = 1;
        } else if (pressed & PM_BACK) {
            *sound = 1;
            pm->act = A_BACK;
            pm->fade = -1;
        } else if (pressed & (PM_UP | PM_DOWN)) {
            int step = pressed & PM_UP ? n - 1 : 1;
            do pm->sel = (pm->sel + step) % n; while (!lines[pm->sel].act);
            *sound = 0;
        }
    }
    if (pm->fade) {
        pm->alpha += pm->fade * dt * 5;
        if (pm->alpha >= 1) { pm->alpha = 1; pm->fade = 0; }
        if (pm->alpha < 0) { pm->alpha = 0; return run(pm, pm->act); }
    }
    return PM_OPEN;
}

// a line of the game font, y its middle: a black copy two pixels right and down, then the line in rgb
static void text(DrawList *out, float k, const char *s, float x, float y, float scale, int align, uint32_t rgb,
                 float alpha) {
    Mat m = {k, 0, 0, k, 0, 0};
    CXform shadow = {{0, 0, 0, alpha}, {0, 0, 0, 0}};
    CXform cx = {{(rgb >> 16 & 255) / 255.0f, (rgb >> 8 & 255) / 255.0f, (rgb & 255) / 255.0f, alpha}, {0, 0, 0, 0}};
    as_render_host_text(s, roundf(x) + 2, roundf(y) + 2, scale, scale, align, m, shadow, out);
    as_render_host_text(s, roundf(x), roundf(y), scale, scale, align, m, cx, out);
}

static int find_export(Movie *mv, const char *name) {
    for (int c = 0; c < 65536; c++)
        if (mv->chars[c].export && !strcmp(mv->names[mv->chars[c].export], name)) return c;
    return -1;
}

// width and height (pixels) of a clip's first frame
static void clip_size(Movie *mv, int cid, float size[2]) {
    DrawList dl = {0};
    render_begin(&dl);
    render_char(mv, cid, MAT_IDENTITY, CX_IDENTITY, 0, &dl);
    float b[4] = {1e30f, 1e30f, -1e30f, -1e30f};
    for (int k = 0; k < dl.n; k++) {
        const float *mb = dl.items[k].mesh->bounds;
        Mat mm = dl.items[k].m;
        for (int q = 0; q < 4; q++) {
            float x = mb[q & 1 ? 2 : 0], y = mb[q & 2 ? 3 : 1];
            float px = mm.a * x + mm.c * y + mm.tx, py = mm.b * x + mm.d * y + mm.ty;
            if (px < b[0]) b[0] = px;
            if (px > b[2]) b[2] = px;
            if (py < b[1]) b[1] = py;
            if (py > b[3]) b[3] = py;
        }
    }
    size[0] = b[2] > b[0] ? (b[2] - b[0]) / 20 : 0;
    size[1] = b[3] > b[1] ? (b[3] - b[1]) / 20 : 0;
    free(dl.items);
    free(dl.cv);
    free(dl.cmd);
}

// a button prompt (the game's art; PlayStation once cc_buttons_playstation has run on the
// file) with its word to the right, at a seventh of the stage in from the left (the accept
// button) or the middle (the one that goes back)
static void prompt(DrawList *out, Movie *mv, float k, int right, const char *label, float alpha) {
    static Movie *seen;
    static int cid[2];
    static float size[2][2];
    if (seen != mv) {
        seen = mv;
        for (int i = 0; i < 2; i++) {
            cid[i] = find_export(mv, i == cc_circle_accepts ? "Abutton" : "Bbutton");   // Cross, Circle
            size[i][0] = size[i][1] = 0;
            if (cid[i] >= 0) clip_size(mv, cid[i], size[i]);
        }
    }
    // (a button's own origin is its middle)
    const float ts = PROMPT_TEXT * pause_menu_text_scale, y = 446 - 10 * (pause_menu_text_scale - 1);
    const float x = STAGE_W * (right ? 0.64f : 0.14f);
    if (cid[right] >= 0) {
        Mat m = {ts * k / 20, 0, 0, ts * k / 20, x * k, y * k};
        CXform cx = {{1, 1, 1, alpha}, {0, 0, 0, 0}};
        render_char(mv, cid[right], m, cx, 0, out);
    }
    text(out, k, label, x + size[right][0] * 0.5f * ts + 8, y, ts, 1, 0xffffff, alpha);
}

void pause_menu_build(const PauseMenu *pm, Movie *mv, float k, DrawList *out) {
    // PAUSE.swf's frame 2 (in a level): the dark veil and the drifting helmets and hearts
    if (mv->root.nframes > 1) {
        const Frame *f = &mv->root.frames[1];
        Mat screen = {k / 20, 0, 0, k / 20, 0, 0};
        for (int i = 0; i < f->count; i++)
            render_char(mv, f->places[i].cid, mat_mul(screen, f->places[i].m), f->places[i].cx, (int)pm->clock, out);
    }
    const char *title;
    const Line *lines;
    int n = page_lines(pm, &title, &lines);
    if (!n) return;
    float a = pm->alpha;
    float ts = pause_menu_text_scale;
    if (title) text(out, k, title, STAGE_W / 2, 52, TITLE_TEXT * ts, 2, 0xffffff, a);
    // evenly in the middle between the title and the prompts
    const float top = title ? 88 : 30, bottom = 418, gap = fminf((bottom - top) / n, 52 * ts);
    for (int i = 0; i < n; i++) {
        float y = (top + bottom) / 2 + (i - (n - 1) / 2.0f) * gap;
        uint32_t c = lines[i].act ? 0xe0e0e0 : 0xffffff;
        if (i == pm->sel) {
            if (pm->flash > 0) {
                c = pm->flash_on ? 0xffff00 : 0xe0e0e0;
            } else {
                int v = (int)(sinf(pm->time * 10) * 34 + 221) & 255;
                c = (uint32_t)v << 16 | (uint32_t)v << 8;
            }
        }
        text(out, k, say(&lines[i]), STAGE_W / 2, y, LINE_TEXT * ts, 2, c, a);
    }
    prompt(out, mv, k, 0, strtab_say("help.select", "Select"), a);
    prompt(out, mv, k, 1, strtab_say("help.back", "Back"), a);
}

void pause_menu_saving(float k, float alpha, DrawList *out) {
    const char *w = strtab_number(596);
    text(out, k, w ? w : "Saving...", STAGE_W / 2, STAGE_H - 26 * pause_menu_text_scale, PROMPT_TEXT * pause_menu_text_scale, 2,
         0xffffff, alpha);
}
