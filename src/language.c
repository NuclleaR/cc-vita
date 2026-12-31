// The language of the texts. See language.h.
#include "language.h"
#include "strtab.h"

#include <stdio.h>
#include <string.h>

static int g_language = CC_ENGLISH;

static const struct { const char *code, *name; } LANGUAGES[CC_LANGUAGES] = {{"en", "English"}, {"uk", "Українська"}};

int cc_language_load(const char *folder) {
    static const char *const endings[] = {"", "_vita"};
    int n = 0;
    for (int i = 0; i < 2; i++) {
        char path[256];
        snprintf(path, sizeof path, "%s%s%s.txt", folder, LANGUAGES[CC_UKRAINIAN].code, endings[i]);
        int got = strtab_load_translation(path);
        if (got > 0) n += got;
    }
    return n;
}

int cc_language(void) { return g_language; }
const char *cc_language_name(int language) { return LANGUAGES[language].name; }
const char *cc_language_code(int language) { return LANGUAGES[language].code; }

int cc_language_of(const char *code) {
    for (int i = 0; i < CC_LANGUAGES; i++)
        if (!strcmp(LANGUAGES[i].code, code)) return i;
    return -1;
}

static const char *text_in(AsVm *vm, AsMc *field, int n, int language) {
    strtab_translate(language != CC_ENGLISH);
    vm->text_field = field;
    const char *s = vm->text_for_number(vm, n);
    vm->text_field = NULL;
    return s;
}

// What a field of cc_language_field keeps: its key, and its words in the file.
#define FIELD_KEY "cc_text_key"
#define FIELD_ENGLISH "cc_text_english"

static void tell_field(AsVm *vm, AsMc *field, int language) {
    const char *key = as_tostr(vm, as_get(vm, as_objv(&field->obj), as_atom(vm, FIELD_KEY)))->s;
    AsVal english = as_get(vm, as_objv(&field->obj), as_atom(vm, FIELD_ENGLISH));
    strtab_translate(language != CC_ENGLISH);
    const char *s = language != CC_ENGLISH ? strtab_get(key) : NULL;
    as_set(vm, as_objv(&field->obj), as_atom(vm, "text"), s ? as_strv(as_str(vm, s)) : english);
}

void cc_language_field(AsVm *vm, AsMc *field, const char *key) {
    AsVal self = as_objv(&field->obj);
    as_set(vm, self, as_atom(vm, FIELD_ENGLISH), as_get(vm, self, as_atom(vm, "text")));
    as_set(vm, self, as_atom(vm, FIELD_KEY), as_strv(as_str(vm, key)));
    tell_field(vm, field, g_language);
}

// The fields under mc with a key of ours, and those that still show the text of their number
// ("ntext"), but for its language.
static void retell(AsVm *vm, AsMc *mc, int from, int to) {
    if (mc->text) {
        AsStr *text = as_atom(vm, "text");
        AsProp *number = as_own(&mc->obj, as_atom(vm, "ntext")), *shown = as_own(&mc->obj, text);
        if (as_own(&mc->obj, as_atom(vm, FIELD_KEY))) {
            tell_field(vm, mc, to);
        } else if (number && shown) {
            const int n = as_toint32(vm, number->v);
            const char *was = text_in(vm, mc, n, from), *now = text_in(vm, mc, n, to);
            if (was && now && !strcmp(as_tostr(vm, shown->v)->s, was))
                as_set(vm, as_objv(&mc->obj), text, as_strv(as_str(vm, now)));
        }
    }
    for (int i = 0; i < mc->ndisp; i++)
        if (mc->disp[i].mc) retell(vm, mc->disp[i].mc, from, to);
}

void cc_language_set(AsVm *vm, int language) {
    if (language < 0 || language >= CC_LANGUAGES) return;
    if (vm && vm->root && vm->text_for_number && language != g_language) retell(vm, vm->root, g_language, language);
    g_language = language;
    strtab_translate(language != CC_ENGLISH);
}

void cc_language_wide(const char *s, uint16_t *out, int cap) {
    const uint8_t *p = (const uint8_t *)s;
    int n = 0;
    while (*p && n < cap - 1) {
        unsigned c = *p++;
        const int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= 0x3F >> more;
        for (int i = 0; i < more && (*p & 0xC0) == 0x80; i++) c = c << 6 | (*p++ & 0x3F);
        out[n++] = c < 0x10000 ? (uint16_t)c : '?';
    }
    out[n] = 0;
}

const char *cc_language_net(const char *english, char *out, size_t cap) {
    // (what a text begins with; the longer one first)
    static const struct { const char *english, *key; } said[] = {
        {"The network isn't available", "vita.net.no_network"},
        {"The host's Castle Crashers is a different version", "vita.net.version"},
        {"The host said no", "vita.net.refused"},
        {"The game's start got lost", "vita.net.start_lost"},
        {"The host left the game", "vita.net.host_left"},
        {"The host left", "vita.net.host_left"},
        {"Lost the connection to the host", "vita.net.lost"},
        {"Couldn't open a game", "vita.net.no_open"},
        {"Couldn't look for games", "vita.net.no_look"},
        {"Couldn't reach that game", "vita.net.no_reach"},
        {"Couldn't reach the public games list", "vita.net.no_list"},
        {"The public games list said no", "vita.net.list_no"},
        {"The public games list isn't working", "vita.net.list_broken"},
        {"the router said no to", "vita.net.router_no"},
        {"no router answered (UPnP off?)", "vita.net.no_router"},
        {"couldn't read the router's description", "vita.net.router_what"},
        {"the router can't open ports (no WAN service)", "vita.net.router_cannot"},
        {"couldn't tell this Vita's address", "vita.net.no_address"},
        {"your internet provider shares your address", "vita.net.shared_address"},
        {"the router didn't give its internet address", "vita.net.no_outside"},
        {"couldn't start", "vita.net.no_start"},
    };
    for (size_t i = 0; i < sizeof said / sizeof *said; i++) {
        const size_t n = strlen(said[i].english);
        if (strncmp(english, said[i].english, n)) continue;
        const char *s = strtab_get(said[i].key);
        if (!s) return english;
        snprintf(out, cap, "%s%s", s, english + n);
        return out;
    }
    return english;
}
