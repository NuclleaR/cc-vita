CC Vita: what is in it, and under which licenses

CC Vita is an unofficial port: a program that runs the data files of your own
copy of Castle Crashers on a PS Vita. It is not made, approved or supported by
The Behemoth. Castle Crashers, its art, audio, texts, names and trademarks
belong to The Behemoth. None of the game's files are in this package, and they
may not be shared.

The program's own source code is under the MIT License: cc-vita.txt.

These libraries are linked into the program (eboot.bin):

  mpg123 1.34.1            LGPL 2.1          mpg123.txt
      Copyright (c) 1995-2020 by Michael Hipp and others, free software under
      the terms of the LGPL v2.1. https://www.mpg123.de
  pthread-embedded         LGPL 2.1, parts MIT    pthread-embedded.txt
      commit 11d2e5722d98c86f33c908fc47b2cf6e55205db5
      https://github.com/vitasdk/pthread-embedded
  newlib                   BSD and similar   newlib.txt
      https://github.com/vitasdk/newlib
  libvita2d                MIT               libvita2d.txt
      https://github.com/xerpi/libvita2d
  vita-headers             MIT               vita-headers.txt
      https://github.com/vitasdk/vita-headers
  libtess2                 SGI Free Software License B 2.0    libtess2.txt
      https://github.com/memononen/libtess2
  zlib                     zlib license
      Copyright (C) 1995-2026 Jean-loup Gailly and Mark Adler
  stb_image 2.30           public domain
      by Sean Barrett and others, http://nothings.org/stb
  libgcc                   GPL 3 with the GCC Runtime Library Exception, which
                           lets programs of any license have it in them

The LGPL libraries: this program uses mpg123 and pthread-embedded, which are
covered by the GNU Lesser General Public License, version 2.1; its text is in
mpg123.txt and pthread-embedded.txt. You may change these libraries and link the
program with your own versions of them:

  - their source, as it was used here, is beside this package where it was
    published: mpg123-1.34.1.tar.bz2 with the recipe it was built by
    (mpg123-VITABUILD), and pthread-embedded-11d2e57.tar.gz;
  - the program's whole source, with how to build it (README.md, "Building"),
    is in the repository of the same release;
  - you may take the program apart to find faults in such changes of your own.
