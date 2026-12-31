// The words and their letters: the text files in two languages, the font with the Ukrainian letters
// added to it, and the menus written with them.
//
// text_test [GAME_DIR]    without it only what needs no file of the game's; build/host/letters.bin
//                         (tools/draw_letters.py) and data/text are read from here
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/as.h"
#include "../src/as_render.h"
#include "../src/cc_buttons.h"
#include "../src/cc_host.h"
#include "../src/help_book.h"
#include "../src/hostfont.h"
#include "../src/language.h"
#include "../src/pause_menu.h"
#include "../src/render.h"
#include "../src/strtab.h"

#define LETTERS "build/host/letters.bin"

static int g_failed;

__attribute__((format(printf, 2, 3))) static void check(int ok, const char *what, ...) {
    va_list a;
    va_start(a, what);
    if (!ok) g_failed++;
    printf("%s  ", ok ? "ok  " : "FAIL");
    vprintf(what, a);
    printf("\n");
    va_end(a);
}

static int same(const char *a, const char *b) { return a && b ? !strcmp(a, b) : a == b; }

// ---- files made for the tests ----------------------------------------------------------

static char g_dir[] = "/tmp/cc_text_test_XXXXXX";

static const char *in_dir(const char *name) {
    static char path[32][128];
    static int next;
    char *p = path[next++ & 31];
    snprintf(p, 128, "%s/%s", g_dir, name);
    return p;
}

static const char *file_of(const char *name, const void *data, size_t n) {
    const char *path = in_dir(name);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(data, 1, n, f) != n) abort();
    fclose(f);
    return path;
}

static const char *text_file(const char *name, const char *text) { return file_of(name, text, strlen(text)); }

typedef struct { uint8_t p[8192]; size_t n; } Bytes;
static void put8(Bytes *b, unsigned v) { b->p[b->n++] = (uint8_t)v; }
static void put16(Bytes *b, int v) { put8(b, v); put8(b, v >> 8); }
static void put32(Bytes *b, uint32_t v) { put16(b, v); put16(b, v >> 16); }

// ---- the words -------------------------------------------------------------------------

static void words(void) {
    strtab_load(text_file("en.txt", "603 = Resume Game\n738 = \\sto exit?\nhelp.back = Back\nonly.english = Yes\n9 = Quit = leave\n"));
    check(same(strtab_number(603), "Resume Game") && same(strtab_get("help.back"), "Back"), "a text goes by its key or number");
    check(same(strtab_number(738), " to exit?"), "\\s keeps the space it begins with");
    check(!strtab_has_translation(), "there is no translation yet");

    check(strtab_load_translation(text_file("uk.txt", "603\tГрати далі\n738\t вийти?\r\n9\tВийти = піти\n10\t\n11\nhelp.back = Назад\n")) == 5,
          "a translation has numbers with a tab, and keys");
    check(strtab_has_translation() && same(strtab_number(603), "Resume Game"), "it isn't used until it is asked for");
    const char *english = strtab_number(603);
    strtab_translate(1);
    check(same(strtab_number(603), "Грати далі") && same(strtab_get("help.back"), "Назад"), "then it is");
    check(same(strtab_number(738), " вийти?"), "after a tab the text is as it is: its spaces stay, the end of the line does not");
    check(same(strtab_number(9), "Вийти = піти"), "and it may have an = in it");
    check(same(strtab_number(10), ""), "or be empty");
    check(same(strtab_get("only.english"), "Yes"), "what isn't translated is in English");
    check(same(strtab_say("nowhere", "otherwise"), "otherwise") && same(strtab_say("help.back", "Back"), "Назад"),
          "a text of the app's own has English of its own");
    check(same(english, "Resume Game"), "a text somebody still holds is not let go");
    strtab_translate(0);
    check(same(strtab_number(603), "Resume Game"), "and back");
    check(strtab_load_translation("/nowhere/uk.txt") < 0, "no file");
}

// ---- the font --------------------------------------------------------------------------

typedef struct { unsigned id; int x, y, w, h, left, top, step, page; } Char;

// A font of these letters on a page of 32 x 16 points: at x, y the ink is x + 16 * y.
static HostFont *font_of(int size, const Char *c, int n, const char *letters) {
    Bytes f = {.n = 0}, d = {.n = 0};
    memcpy(f.p, "BMF\3", 4);
    f.n = 4;
    put8(&f, 1); put32(&f, 14); put16(&f, -size);
    for (int i = 0; i < 12; i++) put8(&f, 0);
    put8(&f, 2); put32(&f, 15); put16(&f, size + 2); put16(&f, size - 4);
    for (int i = 0; i < 11; i++) put8(&f, 0);
    put8(&f, 4); put32(&f, 20 * n);
    for (int i = 0; i < n; i++) {
        put32(&f, c[i].id);
        put16(&f, c[i].x); put16(&f, c[i].y); put16(&f, c[i].w); put16(&f, c[i].h);
        put16(&f, c[i].left); put16(&f, c[i].top); put16(&f, c[i].step);
        put8(&f, c[i].page); put8(&f, 15);
    }
    memcpy(d.p, "DDS ", 4);
    d.n = 128;
    const uint32_t head[] = {12, 16, 16, 32, 88, 32, 92, 0xff0000, 96, 0xff00, 100, 0xff, 104, 0xff000000};
    for (size_t i = 0; i < sizeof head / sizeof *head; i += 2) {
        size_t end = d.n;
        d.n = head[i];
        put32(&d, head[i + 1]);
        d.n = end;
    }
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 32; x++) put32(&d, 0x00ffffff | (uint32_t)((x + 16 * y) & 255) << 24);
    char why[200] = "";
    HostFont *hf = hostfont_load(file_of("t.fnt", f.p, f.n), file_of("t.dds", d.p, d.n), letters, why, sizeof why);
    if (!hf) printf("      %s\n", why);
    return hf;
}

typedef struct { float x0, y0, x1, y1; int u0, v0, u1, v1; } Quad;

static Quad quad_of(const HostFont *hf, unsigned code) {
    const HostGlyph *g = hostfont_glyph(hf, code);
    if (!g || g->box.mesh.nverts != 6) return (Quad){0};
    const Mesh *m = &g->box.mesh;   // vertex 0: the top left, vertex 2: the bottom right
    return (Quad){m->xy[0], m->xy[1], m->xy[4], m->xy[5], (int)lroundf(m->uv[0] * hf->atlas.w), (int)lroundf(m->uv[1] * hf->atlas.h),
                  (int)lroundf(m->uv[4] * hf->atlas.w), (int)lroundf(m->uv[5] * hf->atlas.h)};
}

static int ink_at(const HostFont *hf, int x, int y) { return hf->atlas.rgba[((size_t)y * hf->atlas.w + x) * 4 + 3]; }

enum { UK_A = 0x410, UK_H = 0x413, UK_YA = 0x42f, UK_ZH = 0x416, UK_B = 0x411 };

static const char *letters_file(void) {
    Bytes b = {.n = 0};
    memcpy(b.p, "CCL1", 4);
    b.n = 4;
    put32(&b, 4);
    // code, base, left, top, step, width, height, mirrored
    put32(&b, UK_H); put32(&b, 0); put16(&b, 6); put16(&b, -3); put16(&b, 30); put16(&b, 3); put16(&b, 2); put16(&b, 0);
    put32(&b, UK_A); put32(&b, 'A'); for (int i = 0; i < 6; i++) put16(&b, 0);
    put32(&b, UK_YA); put32(&b, 'R'); for (int i = 0; i < 5; i++) put16(&b, 0);
    put16(&b, 1);
    put32(&b, UK_ZH); put32(&b, 'Q'); for (int i = 0; i < 6; i++) put16(&b, 0);   // the font has no Q
    static const uint8_t ink[6] = {10, 20, 30, 40, 50, 60};
    for (int i = 0; i < 6; i++) put8(&b, ink[i]);
    return file_of("letters.bin", b.p, b.n);
}

static void letters(void) {
    const Char c[] = {{' ', 0, 0, 0, 0, 0, 0, 11, 0},      {'A', 1, 0, 4, 6, 2, 9, 20, 0},  {'R', 8, 2, 5, 7, 1, 8, 21, 0},
                      {0x2014, 0, 0, 2, 2, 0, 20, 40, 0}, {UK_H, 4, 4, 9, 9, 0, 0, 77, 0}, {UK_B, 4, 4, 9, 9, 0, 0, 77, 0},
                      {0x4e00, 0, 0, 9, 9, 0, 0, 60, 0},  {'Z', 0, 0, 3, 3, 0, 0, 9, 1}};
    enum { N = sizeof c / sizeof *c };
    const char *ours = letters_file();
    HostFont *hf = font_of(60, c, N, ours);
    check(hf != NULL, "a font is read with our letters");
    if (!hf) return;

    Quad a = quad_of(hf, 'A'), uk = quad_of(hf, UK_A);
    check(a.x1 - a.x0 == 4 && a.x0 == 2 && a.y0 == 9 && hostfont_glyph(hf, 'A')->advance == 20, "the game's letter is where its file says");
    check(a.u1 - a.u0 == 4 && ink_at(hf, a.u0, a.v0) == 1 && ink_at(hf, a.u0 + 3, a.v0 + 5) == 4 + 16 * 5, "with its own ink");
    check(!memcmp(&a, &uk, sizeof a) && hostfont_glyph(hf, UK_A)->advance == 20, "a letter that looks the same is the same");
    Quad r = quad_of(hf, 'R'), ya = quad_of(hf, UK_YA);
    check(ya.u0 == r.u1 && ya.u1 == r.u0 && ya.v0 == r.v0 && ya.x0 == 21 - 1 - 5 && ya.x1 == 20, "or the other way round");
    Quad h = quad_of(hf, UK_H);
    check(h.x0 == 6 && h.y0 == -3 && h.x1 == 9 && h.y1 == -1 && hostfont_glyph(hf, UK_H)->advance == 30, "ours takes the place of the game's Cyrillic one");
    int ink = 1;
    for (int i = 0; i < 6; i++) ink &= ink_at(hf, h.u0 + i % 3, h.v0 + i / 3) == 10 * (i + 1);
    const uint8_t *px = hf->atlas.rgba + ((size_t)h.v0 * hf->atlas.w + h.u0) * 4;
    check(ink && px[0] == 255 && px[1] == 255 && px[2] == 255, "white, with our ink");
    check(!hostfont_glyph(hf, UK_ZH) && !hostfont_glyph(hf, UK_B) && !hostfont_glyph(hf, 0x4e00) && !hostfont_glyph(hf, 'Z'),
          "no letter: of a base that isn't there, of the game's other Cyrillic, of other pages");
    check(hostfont_glyph(hf, 0x2014) && hostfont_glyph(hf, ' ') && !hostfont_glyph(hf, ' ')->box.mesh.nverts, "there are the long dash and the space");
    int apart = ink_at(hf, h.u0 - 1, h.v0) == 0 && ink_at(hf, h.u1, h.v0) == 0 && ink_at(hf, h.u0, h.v1) == 0 && ink_at(hf, h.u0, h.v0 - 1) == 0;
    check(apart, "with empty points around");

    as_render_set_font(hf);
    check(as_render_host_text_width("А") == as_render_host_text_width("A") && as_render_host_text_width("Г") == 10,
          "a line is as wide as its letters, whatever the language");
    DrawList dl = {0};
    render_begin(&dl);
    as_render_host_text("ГЯ А", 0, 0, 1, 1, 1, MAT_IDENTITY, CX_IDENTITY, &dl);
    check(dl.n == 3, "all of them are drawn (%d)", dl.n);

    // the older copies' font is a third as large
    HostFont *old = font_of(20, c, N, ours);
    Quad small = old ? quad_of(old, UK_H) : (Quad){0};
    check(old && fabsf(small.x0 - 2) < 0.01f && fabsf(small.x1 - 3) < 0.01f && fabsf(small.y0 + 1) < 0.01f && small.u1 - small.u0 == 3 &&
          hostfont_glyph(old, UK_H)->advance == 10,
          "ours shrink to go with the font of an older copy (%.2f..%.2f, %.2f, %d dots)", small.x0, small.x1, small.y0, small.u1 - small.u0);

    HostFont *plain = font_of(60, c, N, NULL);
    check(plain && hostfont_glyph(plain, 'A') && !hostfont_glyph(plain, UK_A), "without our letters there is the game's Latin");
    Bytes bad = {.n = 0};
    memcpy(bad.p, "CCL1", 4);
    bad.n = 4;
    put32(&bad, 5000);
    put32(&bad, UK_H);
    HostFont *cut = font_of(60, c, N, file_of("bad.bin", bad.p, bad.n));
    check(cut && hostfont_glyph(cut, 'A') && !hostfont_glyph(cut, UK_H), "and with a file that is cut short");
}

// ---- the language ----------------------------------------------------------------------

static const char *number_text(AsVm *vm, int n) { (void)vm; return strtab_number(n); }

static const char *shown(AsVm *vm, AsMc *field) { return as_tostr(vm, as_get(vm, as_objv(&field->obj), as_atom(vm, "text")))->s; }

static AsMc *field(AsVm *vm, const char *path) {
    int found;
    AsVal v = as_resolve_path(vm, vm->root, path, &found);
    return found && v.t == V_OBJ && v.o->type == OBJ_MC ? (AsMc *)v.o : NULL;
}

static void switching(void) {
    static EditText et = {.id = 1, .height = 400, .text = "fixme"};
    static Movie m;
    static char *names[] = {"", "one", "two", "three"};
    static Place places[3];
    static Frame frame = {3, places};
    m.stage_w = 848;
    m.stage_h = 480;
    m.fps = 30;
    m.chars[1] = (Character){CHAR_EDITTEXT, 0, &et};
    m.names = names;
    m.nnames = 4;
    for (int i = 0; i < 3; i++) places[i] = (Place){.depth = i + 1, .cid = 1, .name = i + 1, .m = MAT_IDENTITY, .cx = CX_IDENTITY, .uid = i + 1};
    m.root = (Sprite){.nframes = 1, .frames = &frame, .first_stop = -1};
    AsVm *vm = as_new(NULL);
    vm->text_for_number = number_text;
    vm->root = as_mc_new(vm, &m, &m.root, NULL, 0);
    as_tick(vm);
    AsMc *one = field(vm, "one"), *two = field(vm, "two"), *three = field(vm, "three");
    check(one && two && three, "a clip with three fields");
    if (!one || !two || !three) return;

    cc_language_set(NULL, CC_ENGLISH);
    AsStr *ntext = as_atom(vm, "ntext"), *text = as_atom(vm, "text");
    as_set(vm, as_objv(&one->obj), ntext, as_num(603));
    as_set(vm, as_objv(&two->obj), ntext, as_num(603));
    as_set(vm, as_objv(&two->obj), text, as_strv(as_str(vm, "Resume Game x2")));
    as_set(vm, as_objv(&three->obj), text, as_strv(as_str(vm, "Resume Game")));
    check(same(shown(vm, one), "Resume Game"), "a field has the text of its number");
    cc_language_set(vm, CC_UKRAINIAN);
    check(cc_language() == CC_UKRAINIAN && same(shown(vm, one), "Грати далі"), "which is in the new language at once");
    check(same(shown(vm, two), "Resume Game x2") && same(shown(vm, three), "Resume Game"), "what the scripts wrote stays");
    cc_language_set(vm, CC_ENGLISH);
    check(same(shown(vm, one), "Resume Game"), "and back");
    cc_language_field(vm, three, "help.back");
    check(same(shown(vm, three), "Resume Game"), "a field whose words are in the game's file has a key of ours");
    cc_language_set(vm, CC_UKRAINIAN);
    check(same(shown(vm, three), "Назад"), "for the other language");
    cc_language_field(vm, two, "help.back");
    check(same(shown(vm, two), "Назад"), "which may be on before it");
    cc_language_set(vm, CC_ENGLISH);
    check(same(shown(vm, three), "Resume Game") && same(shown(vm, two), "Resume Game x2"), "and has its own words again in English");
    cc_language_set(vm, 7);
    check(cc_language() == CC_ENGLISH, "there is no such language");
    check(cc_language_of("uk") == CC_UKRAINIAN && cc_language_of("en") == CC_ENGLISH && cc_language_of("de") < 0 &&
          same(cc_language_code(CC_UKRAINIAN), "uk"), "the settings file has their codes");
    as_free(vm);
}

static void translation(void) {
    check(cc_language_load("data/text/") > 800, "the translation is read");
    cc_language_set(NULL, CC_UKRAINIAN);
    check(same(strtab_number(603), "Грати далі") && same(strtab_get("pause.title"), "Пауза"), "the game's words and the app's");
    check(same(cc_achievement_name(3), "Зрадник") && strstr(cc_achievement_how(7), "звіряток"), "the achievements");
    char buf[200];
    check(same(cc_language_net("The host left", buf, sizeof buf), "Господар вийшов із гри"), "what went wrong with the network");
    check(same(cc_language_net("Couldn't reach that game (thread 3)", buf, sizeof buf), "Не вдалося зв’язатися з тією грою (thread 3)"),
          "with its details");
    check(same(cc_language_net("Something else", buf, sizeof buf), "Something else"), "or as it came");
    uint16_t wide[8];
    memset(wide, 0xff, sizeof wide);
    cc_language_wide("Код (A—", wide, 8);
    static const uint16_t code[8] = {0x41a, 0x43e, 0x434, ' ', '(', 'A', 0x2014, 0};
    check(!memcmp(wide, code, sizeof code), "the system keyboard's title is in 16 bits a letter");
    memset(wide, 0xff, sizeof wide);
    cc_language_wide("Код гри", wide, 4);
    check(wide[2] == 0x434 && !wide[3] && wide[4] == 0xffff, "as much of it as there is room for");
    cc_language_set(NULL, CC_ENGLISH);
    check(same(cc_achievement_name(3), "The Traitor") && same(cc_language_net("The host left", buf, sizeof buf), "The host left"),
          "and in English");
}

// ---- Settings' language row ------------------------------------------------------------

static void language_row(void) {
    HelpBook hb;
    int sound;
    help_book_open(&hb, HB_SETTINGS, 5, 5, 0, -1);
    help_book_update(&hb, HB_UP, 0.01f, &sound);
    check(hb.row == HB_ROW_LANGUAGE, "the language is the last row of the pause menu's Settings");
    help_book_update(&hb, HB_RIGHT, 0.01f, &sound);
    check(hb.language == CC_UKRAINIAN && hb.changed && sound == 0, "right changes it");
    help_book_update(&hb, HB_RIGHT, 0.01f, &sound);
    check(hb.language == CC_ENGLISH, "it goes round");
    help_book_update(&hb, HB_LEFT, 0.01f, &sound);
    check(hb.language == CC_UKRAINIAN, "to the left, too");
    help_book_update(&hb, HB_DOWN, 0.01f, &sound);
    check(hb.row == HB_ROW_MUSIC, "down from it is the first row");
    help_book_open(&hb, HB_SETTINGS, 5, 5, 0, 1);
    help_book_update(&hb, HB_UP, 0.01f, &sound);
    check(hb.row == HB_ROW_FRESH, "the title's have FRESH Look after it");
    help_book_update(&hb, HB_LEFT, 0.01f, &sound);
    check(hb.fresh == 0 && hb.language == CC_ENGLISH, "which is still its own");
    help_book_open(&hb, HB_ACHIEVEMENTS, 5, 5, 0, -1);
    help_book_update(&hb, HB_NEXT, 0.01f, &sound);
    check(hb.page == 1 && sound == 2, "the achievements have a second page");
    for (int i = 0; i < 100; i++) help_book_update(&hb, 0, 0.01f, &sound);
    help_book_update(&hb, HB_NEXT, 0.01f, &sound);
    check(hb.page == HB_ACHIEVEMENT_PAGES - 1, "and no third");
}

// ---- the menus as they are drawn -------------------------------------------------------

#define K (960 / 848.0f)

typedef struct { unsigned code; float x0, y0, x1, y1, size; } Glyph;   // stage pixels

// The letters in the list, in its order, but for shadows (they are nearly black, and so is the
// book's ink: `dark` says that ink is meant).
static int glyphs_in(const DrawList *dl, const HostFont *hf, int dark, Glyph *out, int cap) {
    int n = 0;
    for (int i = 0; i < dl->n && n < cap; i++) {
        const DrawItem *it = &dl->items[i];
        if (!it->bf || it->bf->bitmap != &hf->atlas) continue;
        if (!dark && it->tint[0] + it->tint[1] + it->tint[2] < 0.3f) continue;
        const HostGlyph *g = (const HostGlyph *)((const char *)it->bf - offsetof(HostGlyph, box));
        const float *b = it->mesh->bounds;
        out[n++] = (Glyph){g->code, (it->m.a * b[0] + it->m.tx) / K, (it->m.d * b[1] + it->m.ty) / K, (it->m.a * b[2] + it->m.tx) / K,
                           (it->m.d * b[3] + it->m.ty) / K, it->m.a * hf->size / K};
    }
    return n;
}

static int code_at(const char **p) {
    const uint8_t *s = (const uint8_t *)*p;
    int c = *s++, more = c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (more) c &= 0x3F >> more;
    while (more--) c = c << 6 | (*s++ & 0x3F);
    *p = (const char *)s;
    return c;
}

// The size this line has among them, 0 if it isn't there.
static float size_of(const Glyph *g, int n, const char *line) {
    for (int i = 0; i < n; i++) {
        int k = i;
        const char *p = line;
        while (*p) {
            int c = code_at(&p);
            if (c == ' ') continue;
            if (k >= n || g[k].code != (unsigned)c) { k = -1; break; }
            k++;
        }
        if (k > i) return g[i].size;
    }
    return 0;
}

// Nothing goes out of the box, no letter lies on another.
static int tidy(const char *what, const Glyph *g, int n, float x0, float y0, float x1, float y1) {
    for (int i = 0; i < n; i++) {
        if (g[i].x0 < x0 || g[i].y0 < y0 || g[i].x1 > x1 || g[i].y1 > y1) {
            printf("      %s: U+%04X at %.0f..%.0f, %.0f..%.0f is outside\n", what, g[i].code, g[i].x0, g[i].x1, g[i].y0, g[i].y1);
            return 0;
        }
        for (int j = i + 1; j < n; j++) {
            float w = fminf(g[i].x1, g[j].x1) - fmaxf(g[i].x0, g[j].x0), h = fminf(g[i].y1, g[j].y1) - fmaxf(g[i].y0, g[j].y0);
            float narrow = fminf(g[i].x1 - g[i].x0, g[j].x1 - g[j].x0);
            // (letters of a line touch a little; the hooks of Q or y reach into the next line)
            if (w > narrow * 0.6f && h > 0.3f * fminf(g[i].size, g[j].size)) {
                printf("      %s: U+%04X and U+%04X at %.0f, %.0f are one on the other\n", what, g[i].code, g[j].code, g[i].x0, g[i].y0);
                return 0;
            }
        }
    }
    return n > 0;
}

static float smallest(const Glyph *g, int n) {
    float s = 1000;
    for (int i = 0; i < n; i++) s = fminf(s, g[i].size);
    return s;
}

static const struct { const char *name; int language; } LANGUAGES[] = {{"English", CC_ENGLISH}, {"Ukrainian", CC_UKRAINIAN}};
enum { MAX_GLYPHS = 2000 };

static void step(PauseMenu *pm, unsigned button) {
    int sound;
    pause_menu_update(pm, button, 1 / 60.0f, &sound);
    for (int i = 0; i < 90; i++) pause_menu_update(pm, 0, 1 / 60.0f, &sound);
}

static void pause_pages(Movie *pause, const HostFont *hf) {
    static Glyph g[MAX_GLYPHS];
    DrawList dl = {0};
    for (int l = 0; l < 2; l++)
        for (int t = 0; t < HB_TEXT_N; t++) {
            cc_language_set(NULL, LANGUAGES[l].language);
            pause_menu_text_scale = hb_text_scale[t];
            PauseMenu pm[4] = {{0}};
            for (int i = 0; i < 4; i++) {
                if (i == 2) pause_menu_open_help(&pm[i]);
                else pause_menu_open(&pm[i], 0);
                step(&pm[i], 0);   // (no button counts before the page has faded in)
            }
            for (int i = 0; i < 4; i++) step(&pm[1], PM_DOWN);
            step(&pm[1], PM_ACCEPT);   // Exit to Main Menu: are you sure?
            step(&pm[3], PM_DOWN);
            step(&pm[3], PM_DOWN);
            step(&pm[3], PM_ACCEPT);   // Information
            int ok = pm[1].page == PG_CONFIRM && pm[1].confirm && pm[3].page == PG_INFO;
            if (!ok) printf("      the pages are %d and %d\n", pm[1].page, pm[3].page);
            for (int p = 0; p < 4; p++) {
                render_begin(&dl);
                pause_menu_build(&pm[p], pause, K, &dl);
                int n = glyphs_in(&dl, hf, 0, g, MAX_GLYPHS);
                char what[64];
                snprintf(what, sizeof what, "%s, page %d", LANGUAGES[l].name, p);
                ok &= tidy(what, g, n, 8, 4, 840, 476);
                if (smallest(g, n) < 24) ok = 0, printf("      %s: letters of %.1f\n", what, smallest(g, n));
                if (p == 0) {
                    float line = size_of(g, n, l ? "До головного меню" : "Exit to Main Menu"), back = size_of(g, n, l ? "Назад" : "Back");
                    check(line >= 28 * hb_text_scale[t] * 0.95f && back >= 24, "the pause menu can be read: %s, size %d: lines %.0f, buttons %.0f",
                          LANGUAGES[l].name, t, line, back);
                }
            }
            check(ok, "and all of it fits");
        }
    pause_menu_text_scale = 1;
    free(dl.items);
}

// The screen's lines that a page of the book has between its title and the buttons, and its width
// between the vines.
enum { PAGE_X0 = 88, PAGE_X1 = 760, PAGE_Y1 = 478 };

static void book_pages(Movie *pause, const HostFont *hf) {
    static Glyph g[MAX_GLYPHS];
    DrawList dl = {0};
    int sound;
    for (int l = 0; l < 2; l++) {
        cc_language_set(NULL, LANGUAGES[l].language);
        const char *name = LANGUAGES[l].name;
        float words = 1000;
        int fits = 1, says = 1, swap = 1;
        for (int fresh = -1; fresh <= 1; fresh += 2)
            for (int choice = 0; choice < 4; choice++) {
                HelpBook hb;
                help_book_open(&hb, HB_SETTINGS, 5, 5, choice & 1, fresh);
                hb.item_switch = choice;
                hb.hud_size = choice;
                hb.text_size = choice % HB_TEXT_N;
                hb.language = cc_language();
                hb.row = choice * 2;
                cc_bind_reset();
                if (choice & 1) {   // Block / Magic with the longest names it can have
                    cc_bind[CC_ACT_BLOCK] = 1;
                    cc_bind[CC_ACT_MAGIC] = 0;
                }
                help_book_update(&hb, 0, 1, &sound);
                render_begin(&dl);
                help_book_build(&hb, pause, K, &dl);
                int n = glyphs_in(&dl, hf, 1, g, MAX_GLYPHS);
                char what[64];
                snprintf(what, sizeof what, "%s, Settings %d", name, choice);
                fits &= tidy(what, g, n, PAGE_X0, 4, PAGE_X1, PAGE_Y1);
                words = fminf(words, smallest(g, n));
                says &= size_of(g, n, l ? "Українська" : "English") > 0 && size_of(g, n, l ? "Мова" : "Language") > 0;
                const char *buttons = !(choice & 1) ? "L / R" : l ? "Трикутник / Квадрат" : "Triangle / Square";
                swap &= size_of(g, n, l ? "Блок / Магія" : "Block / Magic") > 0 && size_of(g, n, buttons) > 0;
            }
        cc_bind_reset();
        check(words >= 22 && fits, "%s Settings can be read (the smallest letters are %.0f) and fit", name, words);
        check(says, "and have the language");
        check(swap, "and Block / Magic with the names of its buttons");

        for (int book = 0; book < 4; book++) {
            if (book == HB_SETTINGS) continue;
            HelpBook hb;
            help_book_open(&hb, book, 5, 5, 0, -1);
            hb.achieved = 0x0a4;
            fits = 1;
            words = 1000;
            int pages = book == HB_HOWTO ? HB_HOWTO_PAGES : book == HB_ACHIEVEMENTS ? HB_ACHIEVEMENT_PAGES : CC_ACTIONS;
            for (int p = 0; p < pages; p++) {
                if (book == HB_CONTROLS) hb.row = p;
                else hb.page = p;
                help_book_update(&hb, 0, 1, &sound);
                render_begin(&dl);
                help_book_build(&hb, pause, K, &dl);
                int n = glyphs_in(&dl, hf, 1, g, MAX_GLYPHS);
                char what[64];
                snprintf(what, sizeof what, "%s, book %d page %d", name, book, p);
                // (How to Play's own fields reach further than the others' words)
                fits &= tidy(what, g, n, book == HB_HOWTO ? 40 : 60, 4, book == HB_HOWTO ? 808 : 788, PAGE_Y1);
                words = fminf(words, smallest(g, n));
            }
            check(fits && words >= (book == HB_HOWTO ? 14 : 20), "%s book %d fits, the smallest letters are %.0f", name, book, words);
        }

        // the longest words of the lobby
        HbPage pg = {.title = strtab_say("vita.wifi.your_public_game", "Your Public Game"), .nlines = 5, .chosen = 1, .code_chosen = -1,
                     .note = strtab_say("vita.wifi.code_help", "Type in the game code the host's Multiplayer page shows"),
                     .accept = strtab_say("vita.wifi.type_code", "Type Code"), .back = strtab_say("vita.wifi.close", "Close"), .alpha = 1};
        pg.line[0] = strtab_say("vita.wifi.host_public", "Host a Public Game");
        pg.line[1] = strtab_say("vita.wifi.join_wifi", "Join on this Wi-Fi");
        pg.line[2] = strtab_say("vita.wifi.join_code", "Join by Game Code");
        pg.line[3] = strtab_say("vita.wifi.list_failed", "Can't get the list right now");
        pg.line[4] = strtab_say("vita.wifi.no_public", "No public games right now");
        render_begin(&dl);
        help_book_build_page(&pg, pause, K, &dl);
        int n = glyphs_in(&dl, hf, 1, g, MAX_GLYPHS);
        check(tidy("the lobby", g, n, PAGE_X0, 4, PAGE_X1, PAGE_Y1) && smallest(g, n) >= 20, "%s lobby fits, the smallest letters are %.0f", name,
              smallest(g, n));
        // and its page with the game's code under the four players
        pg.nlines = 4;
        pg.code = "A88M-AS9";
        pg.code_line = 4;
        pg.note = strtab_say("vita.wifi.code_note", "Game code: friends over the internet join with it");
        render_begin(&dl);
        help_book_build_page(&pg, pause, K, &dl);
        n = glyphs_in(&dl, hf, 1, g, MAX_GLYPHS);
        check(tidy("the code", g, n, PAGE_X0, 4, PAGE_X1, PAGE_Y1), "and with a game code");
    }
    cc_language_set(NULL, CC_ENGLISH);
    free(dl.items);
}

// the middle of a text field's box in its parent (twips), placed with m
static void middle(const EditText *et, Mat m, float out[2]) {
    out[0] = m.tx + m.a * (et->bounds[0] + et->bounds[1]) / 2;
    out[1] = m.ty + m.d * (et->bounds[2] + et->bounds[3]) / 2;
}

// The title's menu: MENU.swf's own script writes its buttons' words, in English.
static void title_menu(Movie *menu) {
    static const struct { const char *field, *english, *ukrainian; } labels[] = {
        {"textLocalGame", "Local Game", "Локальна гра"},
        {"textMultiplayer", "Online Multiplayer", "Мультиплеєр"},
        {"textOptions", "Help & Options", "Довідка й опції"},
    };
    AsVm *vm = as_new(NULL);
    cc_host_init(vm);
    as_render_init(vm);
    vm->root = as_mc_new(vm, menu, &menu->root, NULL, 0);
    cc_native_root_functions(vm, &vm->root->obj);
    for (int i = 0; i < 5; i++) as_tick(vm);
    cc_menu_wifi = 1;
    for (int l = 0; l < 2; l++) {   // the menu opens in one language, Settings switches to the other
        cc_language_set(vm, l ? CC_UKRAINIAN : CC_ENGLISH);
        AsMc *panel = cc_menu_attach(vm, 200, 300);
        for (int i = 0; i < 3; i++) as_tick(vm);
        AsMc *words = panel ? field(vm, "menupanel.txtClip") : NULL;
        check(words != NULL, "the title's menu");
        for (int turn = 0; words && turn < 2; turn++) {
            const int uk = l != turn;
            cc_language_set(vm, uk ? CC_UKRAINIAN : CC_ENGLISH);
            for (size_t i = 0; i < sizeof labels / sizeof *labels; i++) {
                char path[64];
                snprintf(path, sizeof path, "menupanel.txtClip.%s", labels[i].field);
                AsMc *at = field(vm, path);
                const char *is = at ? shown(vm, at) : "no such field", *should = uk ? labels[i].ukrainian : labels[i].english;
                check(same(is, should), "%s's words are %s (%s)", labels[i].field, should, is);
                if (!at || !at->text) continue;
                const float scale = as_mc_global_matrix(at).a, size = scale * at->text->height / 20 / 20;
                const float wide = as_render_host_text_width(is) * scale * at->text->height / 20 / 20;
                check(size >= 1.5f, "as large as the pause menu's lines (%.2f)", size);
                check(wide > 50 && wide <= 280, "and not wider than its button's inside (%.0f)", wide);
                if (i) continue;
                // Local Game's stays where the file has it, larger about its middle
                const Frame *file = &at->parent->def->frames[0];
                float now[2], was[2] = {1e9f, 1e9f};
                middle(at->text, at->m, now);
                for (int p = 0; p < file->count; p++)
                    if (file->places[p].name && same(at->parent->movie->names[file->places[p].name], labels[i].field))
                        middle(at->text, file->places[p].m, was);
                check(fabsf(now[0] - was[0]) < 20 && fabsf(now[1] - was[1]) < 20, "its middle is the button's (%.0f, %.0f; %.0f, %.0f)",
                      now[0] / 20, now[1] / 20, was[0] / 20, was[1] / 20);
            }
        }
    }
    cc_language_set(NULL, CC_ENGLISH);
    as_free(vm);
}

// The whole translation against the font of the player's copy.
static void every_letter(const HostFont *hf) {
    static const char *const files[] = {"data/text/uk.txt", "data/text/uk_vita.txt"};
    static char all[200000];
    int missing = 0, seen = 0;
    for (int f = 0; f < 2; f++) {
        FILE *in = fopen(files[f], "rb");
        size_t n = in ? fread(all, 1, sizeof all - 1, in) : 0;
        if (in) fclose(in);
        all[n] = 0;
        for (const char *p = all; *p;) {
            int c = code_at(&p);
            seen++;
            if (c > ' ' && !hostfont_glyph(hf, c)) { missing++; printf("      no letter U+%04X\n", c); }
        }
    }
    check(seen > 10000 && !missing, "every letter of the translation is in the font");
    check(hf->atlas.w <= 1024 && hf->atlas.h <= 1024, "on a page of %d x %d", hf->atlas.w, hf->atlas.h);
    static const char *const latin = "ABCEHIKMOPTX", *const ours = "АВСЕНІКМОРТХ";
    const char *u = ours;
    int line = 1;
    for (const char *l = latin; *l; l++) {
        Quad a = quad_of(hf, *l), b = quad_of(hf, code_at(&u));
        line &= fabsf(a.y1 - b.y1) <= 3 && fabsf(a.y0 - b.y0) <= 4;
    }
    check(line, "ours stand on a line with the Latin ones");
}

int main(int argc, char **argv) {
    if (!mkdtemp(g_dir)) return 1;
    words();
    letters();
    switching();
    translation();
    language_row();
    char path[3][1024], err[256] = "";
    if (argc < 2) printf("the menus are left out: no folder of the game's files\n");
    else {
        snprintf(path[0], sizeof path[0], "%s/fonts/synjUnicode_20.fnt", argv[1]);
        snprintf(path[1], sizeof path[1], "%s/fonts/synjUnicode_20_0.dds", argv[1]);
        snprintf(path[2], sizeof path[2], "%s/game/pause.swf", argv[1]);
        if (access(path[2], R_OK)) snprintf(path[2], sizeof path[2], "%s/game/PAUSE.swf", argv[1]);
        HostFont *hf = hostfont_load(path[0], path[1], LETTERS, err, sizeof err);
        Movie *pause = swf_load(path[2], err, sizeof err);
        check(hf && pause, "the game's font and PAUSE.swf %s", err);
        snprintf(path[0], sizeof path[0], "%s/strings_help_en.txt", argv[1]);
        strtab_load(path[0]);
        if (hf && pause) {
            cc_buttons_playstation(pause, CC_BTN_STYLE_GREY);
            as_render_set_font(hf);
            every_letter(hf);
            pause_pages(pause, hf);
            book_pages(pause, hf);
            snprintf(path[2], sizeof path[2], "%s/game/menu.swf", argv[1]);
            if (access(path[2], R_OK)) snprintf(path[2], sizeof path[2], "%s/game/MENU.swf", argv[1]);
            Movie *menu = swf_load(path[2], err, sizeof err);
            check(menu != NULL, "MENU.swf %s", err);
            if (menu) title_menu(menu);
        }
    }
    static const char *const made[] = {"en.txt", "uk.txt", "t.fnt", "t.dds", "letters.bin", "bad.bin"};
    for (size_t i = 0; i < sizeof made / sizeof *made; i++) unlink(in_dir(made[i]));
    rmdir(g_dir);
    printf(g_failed ? "%d failed\n" : "all passed\n", g_failed);
    return g_failed != 0;
}
