// The executable's own text font (data/fonts/synjUnicode_20.fnt + _0.dds from the
// user's PC copy): a BMFont whose glyphs are copied into one small atlas.
// The SWF text fields carry placeholder fonts; the game draws all text with this.
//
// Its Cyrillic letters are of another font, round and thin, so the Ukrainian ones are ours: a file
// made by tools/draw_letters.py says which look like a Latin letter of the game's and has the
// pictures of the rest.
#ifndef CC_HOSTFONT_H
#define CC_HOSTFONT_H

#include "swf.h"

typedef struct {
    unsigned code;                  // Unicode
    int16_t xoff, yoff, advance;    // font pixels
    BitmapFill box;                 // two triangles in font pixels (top-left origin), atlas texture
                                    // coordinates; no vertices when there is nothing to draw (a space)
} HostGlyph;

typedef struct HostFont {
    int size;                       // em height in pixels
    int line_height, base;          // pixels; base = baseline below the top of a line
    Bitmap atlas;                   // straight RGBA (white glyphs, coverage in alpha)
    HostGlyph *glyphs;              // by code: Latin-1, punctuation, arrows and our letters
    int nglyphs;
} HostFont;

// Builds the font from the two files; NULL (and a message in err) if they can't be read.
// letters_path: our letters, or NULL (without them only those are missing).
HostFont *hostfont_load(const char *fnt_path, const char *dds_path, const char *letters_path, char *err, int errlen);

// The letter, or NULL if the font has none.
const HostGlyph *hostfont_glyph(const HostFont *hf, unsigned code);

// Puts every glyph's corners in one block of the GPU's memory (alloc, as render_upload's), so the
// text isn't copied for each picture. 0 when there's no memory: it's then copied as before.
int hostfont_upload(HostFont *hf, void *(*alloc)(size_t bytes, void *ctx), void *ctx);

#endif
