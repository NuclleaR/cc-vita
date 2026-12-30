// Cuts the shapes of the game's files into triangles on the PC, so that the Vita needn't: that is most
// of the time a file takes to load. tools/cut_shapes.sh builds and runs it.
//
//   cut_shapes OUT_DIR FILE.swf...     writes OUT_DIR/<file>.cut for each, in small letters
//
// The files stay in their game/ and levels/ folders: which one it is, and what stands next to it,
// says how the engine changes the art before it's cut.
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "../src/cc_buttons.h"
#include "../src/cc_host.h"
#include "../src/render.h"

static int cut(const char *path, const char *out) {
    char folder[1024], name[256], to[1400], beside[1400], err[256] = "";
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    snprintf(folder, sizeof folder, "%.*s", base == path ? 1 : (int)(base - path - 1), base == path ? "." : path);
    snprintf(name, sizeof name, "%s", base);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    for (char *c = name; *c; c++) *c = tolower((unsigned char)*c);
    snprintf(to, sizeof to, "%s/%s.cut", out, name);

    cc_menu_badge_outline = 0;   // as main.c asks: are the PC title's scenes there
    static const char *const scenes[] = {"MENU_VIGNETTES.swf", "menu_vignettes.swf"};
    for (int i = 0; i < 2; i++) {
        snprintf(beside, sizeof beside, "%s/%s", folder, scenes[i]);
        cc_menu_badge_outline |= access(beside, F_OK) == 0;
    }
    const char *in = strrchr(folder, '/');
    const int is_level = !strcasecmp(in ? in + 1 : folder, "levels") || !strcasecmp(base, "QUOFF.swf");

    Movie *m = swf_load(path, err, sizeof err);
    if (!m) { fprintf(stderr, "%s: %s\n", path, err); return 0; }
    cc_prepare_movie(m, is_level);
    CutFile *c = cut_new();
    render_tessellate_cut(m, c);
    const int ok = cut_write(c, to);
    if (!ok) fprintf(stderr, "%s: can't write it\n", to);
    cut_free(c);
    swf_free(m);
    return ok;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "cut_shapes OUT_DIR FILE.swf...\n"); return 2; }
    int failed = 0;
    for (int i = 2; i < argc; i++) failed += !cut(argv[i], argv[1]);
    return failed != 0;
}
