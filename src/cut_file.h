// A movie's fills, cut into triangles ahead of time on the PC (tools/cut_shapes.c): cutting them is
// most of the time a file takes to load. They're in cut/<file>.cut, next to game/ and levels/.
//
// A fill is looked up by its outline, so a file made for another build of the game, or for art the
// engine has changed since, does no harm: what isn't in it is cut here, as without it. The corners
// are kept as numbers of the outline's own points, so the triangles are the same to the bit.
#ifndef CC_CUT_FILE_H
#define CC_CUT_FILE_H

#include "swf.h"

typedef struct CutFile CutFile;

CutFile *cut_new(void);                        // an empty one, to be filled (render_tessellate_cut)
CutFile *cut_read(const char *path);           // NULL: not there, or damaged
int cut_write(CutFile *c, const char *path);   // 1: all of it is there
void cut_free(CutFile *c);

int cut_is_new(const CutFile *c);              // from cut_new: takes fills, has none to give

// tris: x,y of three corners for each triangle, in the order they're drawn
void cut_add(CutFile *c, const ShapeFill *sf, const float *tris, int ntris);
// Puts the fill's triangles in *tris (*cap floats, made bigger if need be). Returns how many
// triangles, or -1: it isn't in the file.
int cut_find(CutFile *c, const ShapeFill *sf, float **tris, int *cap);
void cut_counts(const CutFile *c, int *found, int *missing);   // cut_find's results so far

#endif
