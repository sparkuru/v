"""Package the 2.1.0 models for Vlaina's square viewport."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED
from PIL import Image
from gamepad import ROOT, OUT, xbox

with TemporaryDirectory() as temp:
    root = Path(temp)
    with ZipFile(OUT/'hyw-all-2.1.0.zip') as source:
        source.extractall(root)
    with ZipFile(OUT/'hyw-vlaina-2.1.0.zip','w',ZIP_DEFLATED) as bundle:
        for name in ('hyw','hyw_mirror'):
            keyboard = root/(name+'-2.1.0')
            pad = root/'gamepad'/(name+'_xbox-2.1.0')
            # The overlay helper locates the setting by its unversioned stem.
            stage = pad.rename(root/(name+'_xbox'))
            resources = stage/'resources'
            xbox.overlays(resources, True, name)
            for key,(x,y,label,_) in xbox.BUTTONS.items():
                if not label:
                    continue
                with Image.open(next(resources.glob('*-keys/'+key+'.png'))) as image:
                    a,b,c,d = image.getbbox()
                    assert image.size == (1254,1254)
                    assert abs((a+c)/2-(627+.9*(xbox.pad_x(name)+x-627)))<2
                    assert abs((b+d)/2-(627+.9*(xbox.PAD_Y+y-627)))<2
            for directory,target in [(keyboard,keyboard.name),(stage,pad.name)]:
                for file in sorted(directory.rglob('*')):
                    if file.is_file() and file.name != '.bongo-cat-package.json':
                        bundle.write(file,Path(target)/file.relative_to(directory))
