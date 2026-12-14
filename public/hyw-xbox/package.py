# -*- coding: utf-8 -*-
# pip install Pillow
"""Verify both rigs, render previews, and package the gamepad folders."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

from PIL import Image

from build import PAD_Y, pad_x, BUTTONS, ROOT, overlays, vlaina_frame, main as build_models


def preview(tmp: Path, name: str) -> None:
    """Composite the native button overlays on the same canvas as the model."""
    resources = ROOT/'gamepad'/(name+'_xbox')/'resources'
    for key,(x,y,label,_) in BUTTONS.items():
        if not label:
            continue
        overlay = resources/('left-keys' if x<311 else 'right-keys')/(key+'.png')
        with Image.open(overlay) as image:
            bounds = image.getbbox()
            assert image.size == (1224,708) and bounds
            assert abs((bounds[0]+bounds[2])/2-(258+(pad_x(name)+x)*708/1254)) < 2
            assert abs((bounds[1]+bounds[3])/2-((PAD_Y+y)*708/1254)) < 2
    for state in ('idle','active'):
        raw = (tmp/f'{name}-{state}.rgba').read_bytes()
        model = Image.frombytes('RGBA',(1254,1254),raw)
        frame = Image.new('RGBA',(1224,708))
        frame.alpha_composite(model.resize((708,708),Image.Resampling.LANCZOS),(258,0))
        if state == 'idle':
            frame.save(resources/'cover.png')
        else:
            for key in ('left-keys/LeftTrigger2','right-keys/South'):
                frame.alpha_composite(Image.open(resources/(key+'.png')))
        background = Image.new('RGB',frame.size,'#211c2a')
        background.paste(frame,mask=frame.getchannel('A'))
        background.crop((258,0,966,708)).save(ROOT/f'{name}-{state}.png')


def main(core: Path) -> None:
    """Use the supplied Cubism Core locally without redistributing it."""
    build_models()
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        subprocess.run(['node',ROOT/'verify.cjs',core,tmp],check=True)
        for i in range(2):
            texture = Path(f'hyw.4096/texture_0{i}.png')
            source = ROOT/'gamepad/hyw_xbox'/texture
            other = ROOT/'gamepad/hyw_mirror_xbox/hyw_mirror.4096'/texture.name
            assert source.read_bytes() == other.read_bytes()
            (tmp/f'tex{i}').write_bytes(Image.open(source).convert('RGBA').tobytes())
        subprocess.run(['node',ROOT/'render.cjs',tmp],check=True)
        for name in ('hyw','hyw_mirror'):
            preview(tmp,name)
            vlaina = ROOT/'vlaina'/(name+'_xbox')
            shutil.copytree(ROOT/'gamepad'/vlaina.name,vlaina,dirs_exist_ok=True)
            resources = vlaina/'resources'
            overlays(resources, True, name)
            for state in ('idle','active'):
                frame = Image.frombytes('RGBA',(1254,1254),(tmp/f'{name}-{state}.rgba').read_bytes())
                frame = vlaina_frame(frame, resources)
                if state == 'idle':
                    frame.save(resources/'cover.png')
                else:
                    for key in ('left-keys/DPadUp','right-keys/RightTrigger2'):
                        frame.alpha_composite(Image.open(resources/(key+'.png')))
                    frame.save(ROOT/f'{name}-vlaina.png')
            for key,(x,y,label,_) in BUTTONS.items():
                if label:
                    image = Image.open(resources/('left-keys' if x<311 else 'right-keys')/(key+'.png'))
                    a,b,c,d = image.getbbox()
                    assert image.size == (1254,1254)
                    assert abs((a+c)/2-(627+.9*(pad_x(name)+x-627)))<2
                    assert abs((b+d)/2-(627+.9*(PAD_Y+y-627)))<2
    bundle('gamepad','hyw-xbox.zip')
    bundle('vlaina','hyw-xbox-vlaina.zip')


def bundle(folder: str, filename: str) -> None:
    """Keep the hosts in separate archives."""
    with zipfile.ZipFile(ROOT/filename,'w',zipfile.ZIP_DEFLATED) as archive:
        for item in sorted((ROOT/folder).rglob('*')):
            if item.is_file():
                archive.write(item,item.relative_to(ROOT))
        archive.write(ROOT/'README.md','README.md')


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve())
