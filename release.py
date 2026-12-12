"""Test, build and package DeskSets for Windows 11 x64."""
import hashlib
import os
from pathlib import Path
from subprocess import run
import sys
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
DIST = ROOT / 'dist'
EXE = ROOT / 'DeskSets.exe'
NAME = 'DeskSets-1.0-RC1-EN'
# Include only project files. Local development files stay out of downloads.
SOURCES = (
    '.gitattributes', '.gitignore', 'CHANGELOG.md', 'README.md', 'release.py',
    'src/app.c', 'src/build.py', 'src/explorer.h', 'src/integration.h',
    'src/layout.h', 'src/mock_paths.h', 'src/paths.h', 'src/quick.h',
    'src/smoke.ps1', 'src/split.h', 'src/startup.h', 'src/test.c',
    'src/test.sh', 'src/test_layout.c', 'src/test_split.c',
    'src/test_startup.c', 'src/verify.py', 'src/win.h',
)


def compile_once():
    run([sys.executable, 'src/build.py'], check=True)
    return EXE.read_bytes()


def guide():
    """Use the user sections of the README for the plain-text Windows guide."""
    text, marker, _ = (ROOT / 'README.md').read_text(encoding='utf-8').partition('\n## Build and test\n')
    if not marker or '## Recovery and removal' not in text:
        raise ValueError('Missing user guide sections in README.md')
    lines = []
    for line in text.strip().splitlines():
        if line.startswith('## '):
            line = line[3:].upper()
        line = line.removeprefix('# ').removeprefix('> ')
        lines.append(line.replace('**', '').replace(chr(96), ''))
    return ('\r\n'.join(lines) + '\r\n').encode('utf-8-sig')


def package(label, files):
    out = DIST / f'{NAME}-{label}.zip'
    with ZipFile(out, 'w') as archive:
        for name, contents in files.items():
            info = ZipInfo(name, date_time=(2026, 12, 13, 0, 0, 0))
            info.create_system = 3
            info.external_attr = (0o100755 if name.endswith(('.exe', '.sh')) else 0o100644) << 16
            archive.writestr(info, contents, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(out) as archive:
        if archive.testzip() or archive.namelist() != list(files):
            raise RuntimeError(f'Invalid archive: {out.name}')
        for name, original in files.items():
            if archive.read(name) != original:
                raise RuntimeError(f'Archive content mismatch: {name}')
    return out


def main():
    os.chdir(ROOT)
    DIST.mkdir(exist_ok=True)
    run(['sh', 'src/test.sh'], check=True)
    if compile_once() != compile_once():
        raise RuntimeError('Executable builds differ')
    run([sys.executable, 'src/verify.py'], check=True)
    app = package('Win11-x64', {EXE.name: EXE.read_bytes(), 'README.txt': guide()})
    source = package('Source', {name: (ROOT / name).read_bytes() for name in SOURCES})
    checksums = ''.join(
        f'{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\r\n'
        for f in (app, source, EXE)
    )
    (DIST / 'SHA256SUMS.txt').write_bytes(checksums.encode('ascii'))
    print(checksums, end='')


if __name__ == '__main__':
    main()
