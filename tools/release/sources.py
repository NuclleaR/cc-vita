#!/usr/bin/env python3
"""The sources and the licenses of the libraries in the program, for a VPK that is given to others.

  sources.py OUT [SDK]    OUT/sources: what the LGPL wants published beside the VPK
                          OUT/licenses: the texts that go in it (cmake -DLICENSES_DIR=OUT/licenses)
                          SDK: the VitaSDK it is built with; stops if its libraries are others

Each file is fetched once, and must be the one whose sum is written here. When VitaSDK has a newer
library, change its line here, licenses/README.txt and tests/vpk_test.py."""
import hashlib
import os
import sys
import tarfile
import urllib.request

MPG123 = '1.34.1'
PTHREAD = '11d2e5722d98c86f33c908fc47b2cf6e55205db5'
NEWLIB = '64aa7aa33d4f380451a1f100d19589226cdad334'
HEADERS = 'ebc8f4f7ac8313fe4f74ca95724116b224bad184'
VITA2D = '7b59ed181ebe54191d7ae786f9f2e78fb7a3ddaa'
PACKAGES = '20d445d9ef5f692964708c37d1372c38d6ac3b3d'   # VitaSDK's recipes, as mpg123 became 1.34.1
RAW = 'https://raw.githubusercontent.com/'

mpg123_archive = f'mpg123-{MPG123}.tar.bz2'
pthread_archive = f'pthread-embedded-{PTHREAD[:7]}.tar.gz'
# what is published beside the VPK
SOURCES = {
    mpg123_archive: (f'https://www.mpg123.de/download/mpg123-{MPG123}.tar.bz2',
                     'e96ff1978a60511fa2e23c06bcd056d81f57e2a11de7d3dcbbaca71975fcb0ad'),
    'mpg123-VITABUILD': (f'{RAW}vitasdk/packages/{PACKAGES}/mpg123/VITABUILD',
                         '671a0b9f2d1a9ba0f6c22e1707c0c6dc76051cef0509cba374979362e1b665a2'),
    pthread_archive: (f'https://github.com/vitasdk/pthread-embedded/archive/{PTHREAD}.tar.gz',
                      '4a94ae9b03f0df2ea18dbd409a83e304f11db9d7d1dc0cb3298864054a4a7e9b'),
}
# texts that are fetched as they are
TEXTS = {
    'newlib.txt': (f'{RAW}vitasdk/newlib/{NEWLIB}/COPYING.NEWLIB',
                   '60c00eccf8c5bac75897ead93b96c0c73765b3d2f8e413e98a9daaf45ecdb244'),
    'libvita2d.txt': (f'{RAW}xerpi/libvita2d/{VITA2D}/LICENSE',
                      'bfcd754f76d4c3746c58b62e838becc8f36555b409cd0c1b9b6d665b9d184b68'),
    'vita-headers.txt': (f'{RAW}vitasdk/vita-headers/{HEADERS}/LICENSE.md',
                         '57cfaa2b34577e7d1afe314dca63bfa4e7a3326080b59f21fd1c50048268c160'),
}
# texts out of the archives above
FROM_ARCHIVES = {
    'mpg123.txt': (mpg123_archive, ('COPYING', 'AUTHORS')),
    'pthread-embedded.txt': (pthread_archive, ('COPYING', 'COPYING.vita', 'CONTRIBUTORS.ptw32', 'COPYING.LIB')),
}


def fetch(path, url, want):
    if not os.path.exists(path):
        print('fetching', url)
        with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'curl'}), timeout=60) as r:
            data = r.read()
        with open(path + '.part', 'wb') as f:
            f.write(data)
        os.rename(path + '.part', path)
    have = hashlib.sha256(open(path, 'rb').read()).hexdigest()
    if want != have:
        sys.exit(f'{path}: its sum is {have}, not {want}')


def same_as_sdk(sdk):
    built = dict(line.split()[:2] for line in open(os.path.join(sdk, 'version_info.txt')) if len(line.split()) == 2)
    for name, commit in (('pthread-embedded', PTHREAD), ('newlib', NEWLIB), ('vita-headers', HEADERS)):
        if built.get(name) != commit:
            sys.exit(f'this VitaSDK has {name} {built.get(name)}, not {commit}')
    library = open(os.path.join(sdk, 'arm-vita-eabi/lib/libmpg123.a'), 'rb').read()
    if f'mpg123-{MPG123}/'.encode() not in library:
        sys.exit(f'this VitaSDK\'s mpg123 is not {MPG123}')
    print('the sources are those of this VitaSDK\'s libraries')


def main(out, sdk=None):
    sources, licenses = os.path.join(out, 'sources'), os.path.join(out, 'licenses')
    for folder in (sources, licenses):
        os.makedirs(folder, exist_ok=True)
    for name, (url, want) in SOURCES.items():
        fetch(os.path.join(sources, name), url, want)
    for name, (url, want) in TEXTS.items():
        fetch(os.path.join(licenses, name), url, want)
    for name, (archive, files) in FROM_ARCHIVES.items():
        with tarfile.open(os.path.join(sources, archive)) as tar:
            top = tar.getnames()[0].split('/')[0]
            texts = [f'==== {f} ====\n\n'.encode() + tar.extractfile(f'{top}/{f}').read() for f in files]
        with open(os.path.join(licenses, name), 'wb') as f:
            f.write(b'\n\n'.join(texts))
    if sdk:
        same_as_sdk(sdk)


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    main(*sys.argv[1:])
