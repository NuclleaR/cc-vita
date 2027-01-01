#!/usr/bin/env python3
"""A VPK that may be given to others: nothing of the game's in it, a name that says it is not the
game's makers', and the licenses of everything that is in the program.

  vpk_test.py VPK [MAP]    MAP: the linker's map of the same build (cc_vita.map), to see that no
                           library is in the program that the licenses don't speak of

tools/release/make_release.sh runs it on what it has built."""
import os
import re
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONTENTS = 'sce_sys/livearea/contents/'
ART = ('sce_sys/icon0.png', CONTENTS + 'bg.png', CONTENTS + 'startup.png')
OTHERS = ('sce_sys/param.sfo', 'eboot.bin', 'letters.bin', 'text/uk.txt', 'text/uk_vita.txt', CONTENTS + 'template.xml')
LGPL = 'GNU LESSER GENERAL PUBLIC LICENSE'
# what has to be in each text
LICENSES = {
    'README.txt': ('The Behemoth', 'mpg123 1.34.1', 'pthread-embedded', 'newlib', 'libvita2d', 'vita-headers',
                   'libtess2', 'zlib', 'stb_image', 'libgcc', 'LGPL'),
    'cc-vita.txt': ('MIT License', 'unclejahjah'),
    'libtess2.txt': ('SGI FREE SOFTWARE LICENSE B', 'Silicon Graphics'),
    'libvita2d.txt': ('MIT License', 'Sergi Granell'),
    'vita-headers.txt': ('vitasdk', 'Permission is hereby granted'),
    'newlib.txt': ('Red Hat', 'Regents of the University of California'),
    'mpg123.txt': (LGPL, 'Michael Hipp'),
    'pthread-embedded.txt': (LGPL, 'Ross P. Johnson', 'Davee'),
}
# the libraries of the link, and the text that speaks of each
LIBRARIES = {'libc': 'newlib.txt', 'libm': 'newlib.txt', 'libmpg123': 'mpg123.txt',
             'libpthread': 'pthread-embedded.txt', 'libvita2d': 'libvita2d.txt', 'libz': 'README.txt',
             'libgcc': 'README.txt'}
failed = 0


def check(ok, what):
    global failed
    print(('ok    ' if ok else 'FAIL  ') + what)
    failed += not ok


def sfo(data):
    """param.sfo's entries"""
    magic, _, keys, values, count = struct.unpack_from('<4sIIII', data)
    assert magic == b'\0PSF'
    out = {}
    for i in range(count):
        key, kind, size, _, at = struct.unpack_from('<HHIII', data, 20 + i * 16)
        name = data[keys + key:data.index(b'\0', keys + key)].decode()
        value = data[values + at:values + at + size]
        out[name] = struct.unpack('<I', value)[0] if kind == 0x0404 else value.rstrip(b'\0').decode()
    return out


def picture(data):
    """What a PNG shows: its header, colours and points (two zlibs pack the same ones differently)"""
    at, parts = 8, {}
    while at < len(data):
        size, kind = struct.unpack_from('>I4s', data, at)
        parts[kind] = parts.get(kind, b'') + data[at + 8:at + 8 + size]
        at += 12 + size
    return parts[b'IHDR'], parts.get(b'PLTE'), zlib.decompress(parts[b'IDAT'])


with zipfile.ZipFile(sys.argv[1]) as z:
    names = [n for n in z.namelist() if not n.endswith('/')]
    strange = sorted(set(names) - set(ART) - set(OTHERS) - {'licenses/' + n for n in LICENSES})
    check(not strange, 'no file that nobody has looked at' + (': ' + ', '.join(strange) if strange else ''))

    with tempfile.TemporaryDirectory() as own:
        drawn = subprocess.run([sys.executable, os.path.join(REPO, 'tools/livearea/draw_cover.py'), own])
        for name in ART:
            ok = (drawn.returncode == 0 and name in names and
                  picture(z.read(name)) == picture(open(os.path.join(own, name), 'rb').read()))
            check(ok, f'{name} is the one draw_cover.py draws, not the game\'s art')

    about = sfo(z.read('sce_sys/param.sfo'))
    for key in ('TITLE', 'STITLE'):
        check('unofficial' in about[key].lower(), f'{key} says it is unofficial ("{about[key]}")')
        check('castle crashers' not in about[key].lower(), f'{key} is not the game\'s own name')

    for name, wanted in LICENSES.items():
        text = z.read('licenses/' + name).decode('utf-8', 'replace') if 'licenses/' + name in names else ''
        missing = [w for w in wanted if w.lower() not in text.lower()]
        check(not missing, f'licenses/{name}' + (' lacks: ' + ', '.join(missing) if missing and text else ' is there'))

if len(sys.argv) > 2:
    archives = set(re.findall(r'^/\S*/(lib\w+)\.a\(', open(sys.argv[2], errors='replace').read(), re.M))
    linked = {a for a in archives if not re.search(r'_stub(_weak)?$', a)}
    check(len(linked) > 3, f'the map names the libraries ({", ".join(sorted(linked))})')
    unknown = sorted(linked - set(LIBRARIES))
    check(not unknown, 'the licenses speak of every one' + (', but not of ' + ', '.join(unknown) if unknown else ''))

print('all passed' if not failed else f'{failed} failed')
sys.exit(failed > 0)
