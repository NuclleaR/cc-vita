// The language the texts are in: English from the player's own copy (strtab.h), or a translation
// that comes with the app: data/text/<code>.txt has the game's words by their numbers and
// data/text/<code>_vita.txt the app's own.
#ifndef CC_LANGUAGE_H
#define CC_LANGUAGE_H

#include <stddef.h>
#include <stdint.h>

#include "as.h"

enum { CC_ENGLISH, CC_UKRAINIAN, CC_LANGUAGES };

// Reads the translation from a folder ("app0:text/"); the number of its texts. It isn't used yet.
int cc_language_load(const char *folder);

int cc_language(void);
// From now on the texts are in this language, the ones vm's clips show by their numbers too (vm
// may be NULL). A number that is no language changes nothing.
void cc_language_set(AsVm *vm, int language);

// This field's words are in the game's file, not a number of its table: what it shows now is its
// English, and the text of the key (strtab.h) goes there in the other languages.
void cc_language_field(AsVm *vm, AsMc *field, const char *key);

const char *cc_language_name(int language);    // in the language itself, for Settings
const char *cc_language_code(int language);     // "en", "uk": for settings.txt
int cc_language_of(const char *code);           // -1: no such language

// What the network code says went wrong (net.c, lobby.c and upnp.c say it in English: it goes to
// the log and to the other Vitas, too), in this language; out is for the ones with details after
// them.
const char *cc_language_net(const char *english, char *out, size_t cap);

// UTF-8 to the 16 bits a letter the system's dialogs take; cap is out's room, its final 0 with it.
void cc_language_wide(const char *s, uint16_t *out, int cap);

#endif
