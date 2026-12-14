# -*- coding: utf-8 -*-
"""Package verified hyw runtime files for each host from a clean checkout."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

PUBLIC = Path(__file__).resolve().parent
VERSION = '1.1.1'
NAMES = ('hyw', 'hyw_mirror')


def runtime_files(folder: Path, host: str, pad: bool) -> list[str]:
    """Select only manifest dependencies and the host's input assets."""
    manifest, = folder.glob('*.model3.json')
    refs = json.loads(manifest.read_text(encoding='utf-8'))['FileReferences']
    files = [manifest.name, refs['Moc'], refs['DisplayInfo'], refs['Physics'], *refs['Textures']]
    files.extend(e['File'] for e in refs['Expressions'])
    files.extend(m['File'] for group in refs['Motions'].values() for m in group)
    if pad:
        files.extend(['resources/background.png', 'resources/cover.png'])
        for side, keys in (
            ('left', 'DPadDown DPadLeft DPadRight DPadUp LeftTrigger LeftTrigger2 Select'),
            ('right', 'East North RightTrigger RightTrigger2 South Start West'),
        ):
            files.extend(f'resources/{side}-keys/{key}.png' for key in keys.split())
        if host == 'bongocat':
            files.append('.bongo-cat-mode')
    elif host == 'vlaina':
        files.append('vlaina.json')
    return sorted(set(files))


def add(archive: ZipFile, name: str, source: Path) -> None:
    """Use fixed timestamps and portable read permissions."""
    entry = ZipInfo(name)
    entry.create_system = 3
    entry.external_attr = 0o100644 << 16
    archive.writestr(entry, source.read_bytes(), compress_type=ZIP_DEFLATED)


def package(output: Path, host: str) -> str:
    """Bundle both orientations and input modes for one host."""
    target = output / f'hyw-{host}-{VERSION}.zip'
    group = 'vlaina' if host == 'vlaina' else 'gamepad'
    with ZipFile(target, 'x') as archive:
        add(archive, 'README.md', PUBLIC.parent / 'docs/releases' / f'{VERSION}.md')
        for name in NAMES:
            for pad in (False, True):
                folder = (PUBLIC / 'hyw-xbox' / group / (name + '_xbox')
                          if pad else PUBLIC / 'hyw-v4' / name)
                prefix = 'gamepad/' if pad and host == 'bongocat' else ''
                for file in runtime_files(folder, host, pad):
                    if Path(file).is_absolute() or '..' in Path(file).parts:
                        raise ValueError(file)
                    add(archive, f'{prefix}{folder.name}/{file}', folder / file)
    return f'{hashlib.sha256(target.read_bytes()).hexdigest()}  {target.name}\n'


def main(core: Path, output: Path) -> None:
    """Build keyboard first because the Xbox rig reuses its character files."""
    output.mkdir(parents=True, exist_ok=False)
    keyboard = PUBLIC / 'hyw-v4'
    for script in ('draw.py', 'build.py'):
        subprocess.run([sys.executable, '-B', script], cwd=keyboard, check=True)
    subprocess.run(['node', 'verify.cjs', core], cwd=keyboard, check=True)
    subprocess.run([sys.executable, '-B', 'package.py', core], cwd=PUBLIC / 'hyw-xbox', check=True)
    checksums = ''.join(package(output, host) for host in ('vlaina', 'bongocat'))
    (output / 'SHA256SUMS.txt').write_text(checksums, encoding='ascii')


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
