"""Package a tested Release build with the Windows x64 Qt 6.8.3 SDK."""

import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
DIST = ROOT / 'dist'
QT_VERSION = '6.8.3'
SETUP_REVISION = 2
QT_URL = f'https://download.qt.io/archive/qt/6.8/{QT_VERSION}/submodules/'
# Published by the Qt archive alongside each source tarball.
QT_SOURCES = {
    'qtbase': '56001b905601bb9023d399f3ba780d7fa940f3e4861e496a7c490331f49e0b80',
    'qtsvg': '35eb516460f00f264eb504baa253432384351cf23fb9980a5857190e8deef438',
    'qttranslations': 'c3c61d79c3d8fe316a20b3617c64673ce5b5519b2e45535f49bee313152fa531',
}


def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def qt_notices(cache, qt, licenses):
    """Include the SDK's attributions and matching upstream license texts."""
    cache.mkdir(exist_ok=True)
    texts = {}
    sources = DIST / f'Qt-{QT_VERSION}-sources.zip'
    with zipfile.ZipFile(sources, 'w') as bundle:
        for module, checksum in QT_SOURCES.items():
            shutil.copy2(qt / 'sbom' / f'{module}-{QT_VERSION}.spdx', licenses)
            archive = cache / f'{module}-everywhere-src-{QT_VERSION}.tar.xz'
            if not archive.exists() or digest(archive) != checksum:
                print('Fetching', archive.name, flush=True)
                with urllib.request.urlopen(QT_URL + archive.name, timeout=120) as response:
                    with archive.open('wb') as output:
                        shutil.copyfileobj(response, output)
                if digest(archive) != checksum:
                    raise ValueError(f'SHA-256 mismatch: {archive.name}')
            bundle.write(archive, archive.name)
            with tarfile.open(archive, 'r|xz') as tar:
                for entry in tar:
                    if not entry.isfile():
                        continue
                    path = Path(entry.name)
                    if path.parent.name == 'LICENSES' or (path.parts[1] == 'src' and re.search(
                            r'(^|[-_])(licen[cs]e|copying|copyright)(?:\b|_)', path.name, re.I)):
                        content = tar.extractfile(entry).read()
                        if content not in texts:
                            texts[content] = path.as_posix()
    with (licenses / 'Qt-licenses.txt').open('wb') as out:
        for content, name in texts.items():
            out.write(f'\n--- {name} ---\n\n'.encode() + content + b'\n')
    return sources


def stage_associations(stage, include):
    """Use the GUI's format list for both registration and unregistration."""
    formats = (HERE.parent / 'formats.h').read_text(encoding='utf-8')
    suffixes = re.findall(r'"([a-z0-9]+)"', formats)
    if not suffixes or len(suffixes) != len(set(suffixes)):
        raise ValueError('Expected unique archive suffixes in formats.h')
    aliases = {'tgz': 'gz', 'txz': 'xz', 'tbz2': 'bz2', 'jar': 'zip', 'apk': 'zip', '001': 'split'}
    icons = stage / 'archive-icons'
    icons.mkdir()
    with include.open('w', encoding='ascii') as script:
        script.write('!macro ForEachArchive ACTION\n')
        for ext in suffixes:
            icon = aliases.get(ext, ext)
            shutil.copy2(ROOT / 'CPP/7zip/Archive/Icons' / f'{icon}.ico', icons / f'{ext}.ico')
            script.write(f'  !insertmacro ${{ACTION}} {ext} {ext.upper()}\n')
        script.write('!macroend\n')


def package(build):
    cache = (build / 'CMakeCache.txt').read_text(encoding='utf-8')
    qt = Path(re.search(r'^Qt6_DIR:PATH=(.+)$', cache, re.M)[1]).parents[2]
    strip = re.search(r'^CMAKE_STRIP:FILEPATH=(.+)$', cache, re.M)[1]
    header = (ROOT / 'C/7zVersion.h').read_text(encoding='utf-8')
    version = re.search(r'#define MY_VERSION_NUMBERS "([0-9.]+)"', header)[1]
    name = f'7zip-desktop-{version}-windows-x64'
    DIST.mkdir(exist_ok=True)
    portable = DIST / f'{name}-portable.zip'
    installer = DIST / f'7zip-desktop-{version}-r{SETUP_REVISION}-windows-x64-setup.exe'
    with tempfile.TemporaryDirectory(dir=build) as tmp:
        stage = Path(tmp) / name
        subprocess.run(['cmake', '--install', build, '--prefix', stage, '--strip'], check=True)
        # Some cross toolchains ship unstripped runtime DLLs. Leave Qt untouched.
        for dll in stage.glob('lib*.dll'):
            subprocess.run([strip, '--strip-debug', dll], check=True)
        licenses = stage / 'licenses'
        shutil.copy2(HERE / 'runtime-notices.txt', licenses)
        sources = qt_notices(build / 'notices', qt, licenses)
        with zipfile.ZipFile(portable, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as bundle:
            for path in sorted(stage.rglob('*')):
                if path.is_file():
                    bundle.write(path, path.relative_to(tmp))
        # Shell integration files are not needed in the portable ZIP.
        formats = Path(tmp) / 'formats.nsh'
        stage_associations(stage, formats)
        remove = Path(tmp) / 'remove.nsh'
        with remove.open('w', encoding='utf-8') as script:
            for path in sorted(stage.rglob('*'), reverse=True):
                if path.name == '7zip-desktop.exe':
                    continue  # checked separately for a running instance
                command = 'RMDir' if path.is_dir() else 'Delete'
                filename = str(path.relative_to(stage)).replace('/', '\\')
                script.write(f'{command} "$INSTDIR\\{filename}"\n')
        flag = '/' if os.name == 'nt' else '-'
        subprocess.run(['makensis', flag + 'V2', flag + 'INPUTCHARSET', 'UTF8',
                        flag + f'DVERSION={version}', flag + f'DSTAGE={stage}',
                        flag + f'DOUTPUT={installer}', flag + f'DREMOVE_LIST={remove}',
                        flag + f'DFORMATS={formats}', flag + f'DREVISION={SETUP_REVISION}',
                        'installer.nsi'], cwd=HERE, check=True)
    with (DIST / f'{name}-SHA256SUMS.txt').open('w', encoding='ascii', newline='\n') as sums:
        for artifact in (installer, portable, sources):
            print(artifact.name, artifact.stat().st_size, 'bytes')
            sums.write(f'{digest(artifact)}  {artifact.name}\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path, nargs='?', default=ROOT / 'build/win')
    package(parser.parse_args().build.resolve())
