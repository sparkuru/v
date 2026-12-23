"""Package both orientations and an optional copy of the activity client."""
import json
from pathlib import Path
import zipfile
from hashlib import sha256

root = Path(__file__).resolve().parent
repo = root.parents[1]
plugin = repo / 'bongocat/plugins/activity'
out = repo / 'dist/hyw-2.1.0'
out.mkdir(parents=True, exist_ok=True)
profiles = json.loads((plugin / 'profiles.json').read_text())
profiles.update(json.loads((root / 'profiles.json').read_text()))
files = []
with zipfile.ZipFile(out / 'hyw-2.1.0.zip', 'w', 8) as package:
    for model in ('hyw', 'hyw_mirror'):
        directory = root / (model + '-2.1.0')
        config = model + '.model3.json'
        refs = json.loads((directory / config).read_text())['FileReferences']
        names = [config, '.bongo-cat-package.json', 'vlaina.json', refs['Moc'],
                 refs['DisplayInfo'], refs['Physics'], *refs['Textures']]
        names.extend(e['File'] for e in refs['Expressions'])
        names.extend(e['File'] for group in refs['Motions'].values() for e in group)
        for name in sorted(set(names)):
            file = directory / name
            path = file.relative_to(root).as_posix()
            package.write(file, path)
            files.append(f'{sha256(file.read_bytes()).hexdigest()}  {path}\n')
(out / 'files.txt').write_text(''.join(files))
with zipfile.ZipFile(out / 'activity-2.1.0.zip', 'w', 8) as package:
    for filename in ['activity.py', 'test_activity.py', 'README.md']:
        package.write(plugin / filename, filename)
    package.write(repo / 'bongocat/LICENSE', 'LICENSE')
    package.writestr('profiles.json', json.dumps(profiles,indent=2)+'\n')
(out / 'SHA256SUMS.txt').write_text(''.join(
    f'{sha256(f.read_bytes()).hexdigest()}  {f.name}\n' for f in sorted(out.glob('*.zip'))))
