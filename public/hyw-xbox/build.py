# -*- coding: utf-8 -*-
# pip install Pillow
"""Build a standalone Xbox controller rig for the two hyw characters."""
import importlib.util
import json
from pathlib import Path
import shutil
import struct

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent
V4 = ROOT.parent / 'hyw-v4'
SPEC = importlib.util.spec_from_file_location('hyw_v4', V4 / 'build.py')
V4_BUILD = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(V4_BUILD)
INK, EDGE, LIGHT, PINK = '#20162e', '#d5afe9', '#f7e9ff', '#e367a4'
FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
STICKS = [(137, 158), (382, 254)]
BUTTONS = {
    'South': (478, 230, 'A', '#91eab4'), 'East': (534, 174, 'B', '#ff8e9b'),
    'West': (422, 174, 'X', '#88caff'), 'North': (478, 118, 'Y', '#ffdc82'),
    'DPadLeft': (176, 254, '◀', LIGHT), 'DPadRight': (270, 254, '▶', LIGHT),
    'DPadUp': (223, 207, '▲', LIGHT), 'DPadDown': (223, 301, '▼', LIGHT),
    'LeftTrigger': (130, 63, 'LB', LIGHT), 'RightTrigger': (492, 63, 'RB', LIGHT),
    'LeftTrigger2': (207, 63, 'LT', LIGHT), 'RightTrigger2': (415, 63, 'RT', LIGHT),
    'Select': (260, 144, '▣', LIGHT), 'Start': (362, 144, '≡', LIGHT),
    'StickLeftDown': (*STICKS[0], '', LIGHT), 'StickRightDown': (*STICKS[1], '', LIGHT),
}



def controller(active: str = '') -> Image.Image:
    """Draw the shell or one pressed control at double resolution."""
    image = Image.new('RGBA', (1244, 828))
    draw = ImageDraw.Draw(image)

    def box(x: int, y: int, w: int, h: int) -> tuple:
        return ((x-w)*2, (y-h)*2, (x+w)*2, (y+h)*2)

    if not active:
        # Sample the left grip and mirror its outline about the center.
        half = [(311, 50), (235, 29), (118, 29), (79, 49), (53, 117), (17, 269),
                (10, 352), (24, 391), (58, 405), (89, 396), (158, 334), (311, 334)]
        for _ in range(4):
            half = [half[0]] + [tuple((a*k+b*(4-k))/4 for a,b in zip(p,q))
                                for p,q in zip(half, half[1:]) for k in (3,1)] + [half[-1]]
        path = [(2*x,2*y) for x,y in half] + [(1244-2*x,2*y) for x,y in reversed(half)]
        draw.polygon(path, '#49375e')
        draw.line(path, INK, 24)
        draw.line(path, EDGE, 10)
        for x in (83, 539):
            draw.line([(2*x, 540), (2*(x+(-35 if x<311 else 35)), 705)], '#624974', 10)
        draw.ellipse(box(311, 98, 25, 25), INK, EDGE, 4)
        draw.text((622, 196), '✦', font=ImageFont.truetype(FONT, 63), fill=LIGHT, anchor='mm')
        draw.ellipse(box(223, 254, 75, 75), '#322540')
        draw.rounded_rectangle(box(223,254,68,21), 10, INK)
        draw.rounded_rectangle(box(223,254,21,68), 10, INK)
    for name, (x,y,label,color) in BUTTONS.items():
        if active and name != active:
            continue
        fill = PINK if active else INK
        if not label:
            draw.ellipse(box(x,y,55,55), fill, LIGHT if active else EDGE, 7)
            continue
        if 'Trigger' in name:
            draw.rounded_rectangle(box(x,y,36,18), 20, fill, EDGE, 3)
        elif name.startswith('DPad'):
            draw.rounded_rectangle(box(x,y,20,20), 9, fill)
        else:
            radius = 26 if name not in ('Select','Start') else 19
            draw.ellipse(box(x,y,radius,radius), fill, color, 5)
        size = 22 if len(label)>1 or name.startswith('DPad') else 29
        font = ImageFont.truetype(FONT, size*2)
        l,t,r,b = font.getbbox(label)
        draw.text((2*x-(l+r)/2,2*y-(t+b)/2), label, 'white' if active else color, font)
    return image


# The two pairs of consecutive binding indices in the hyw rig are 10/9 and 8/7.
PARAMS = {3:'CatParamStickLeftDown', 11:'CatParamStickRightDown',
          10:'CatParamStickLX', 9:'CatParamStickLY', 8:'CatParamStickRX', 7:'CatParamStickRY'}


def artwork() -> tuple:
    """Pack the controller, two click indicators and two movable caps."""
    atlas = Image.new('RGBA', (2048,2048))
    layers = {}

    def pack(slot: int, tile: Image.Image, x: int, y: int, u: int, v: int) -> None:
        atlas.paste(tile,(u,v))
        layers[slot] = (dict(x=316+x,y=829+y,w=tile.width/2,h=tile.height/2,
                             param=slot in (59,61)),u,v)

    pack(58,controller(),0,0,10,10)
    cap = Image.new('RGBA',(148,148))
    draw = ImageDraw.Draw(cap)
    draw.ellipse((0,0,147,147), '#705681', LIGHT, 6)
    draw.ellipse((16,16,131,131), '#382943', '#9977ae', 4)
    draw.arc((29,29,118,118), 210,305, EDGE,5)
    for j,(cx,cy) in enumerate(STICKS):
        click = controller(('StickLeftDown','StickRightDown')[j])
        tile = click.crop(click.getbbox())
        pack(59+2*j,tile,cx-55,cy-55,10+j*240,860)
        pack(65+4*j,cap,cx-37,cy-37,510+j*170,860)
    return atlas,layers


def rig(source: bytes, layers: dict) -> bytes:
    """Replace the two single-axis meshes with four-corner XY keyforms."""
    data = bytearray(V4_BUILD.compile_model(source,layers))
    offsets = struct.unpack_from('<480I',data,64)

    def read(section: int, index: int) -> int:
        return struct.unpack_from('<i',data,offsets[section]+index*4)[0]

    def write(section: int, index: int, value: float, fmt: str = 'i') -> None:
        struct.pack_into('<'+fmt,data,offsets[section]+index*4,value)

    for i in range(struct.unpack_from('<i',data,offsets[0]+20)[0]):
        start = offsets[50]+64*i
        if data[start:start+8] != b'ParamKey':
            continue
        name = PARAMS.get(i, f'ParamUnused{i}')
        struct.pack_into('<64s',data,start,name.encode())
        if name.endswith(('X','Y')):
            write(52,i,-1.,'f')
            write(77,read(75,read(56,i)),-1.,'f')
            write(77,read(103,i),-1.,'f')
    # The original file also contains hidden copies of the key meshes.
    # Freeze these at their neutral form before reusing the input groups.
    for old in range(58):
        if read(34,old) in (*range(18,27),28,29,30):
            write(34,old,0)
            write(36,old,1)
    # Retired controls must stay invisible even when their reused axis is active.
    for old in range(58,86):
        if old not in layers:
            write(34,old,0)
            write(35,old,read(35,86))
            write(36,old,1)
    for slot in (65,69):
        group = read(34,slot)
        write(74,group,2)
        base = read(35,slot)
        write(36,slot,4)
        layer = layers[slot][0]
        for k in range(4):
            form = base+k
            write(68,form,1.,'f')
            write(69,form,980.,'f')
            pos = read(70,form)
            for corner,(dx,dy) in enumerate(((0,0),(74,0),(74,74),(0,74))):
                x = layer['x']+dx+13*(1 if k&1 else -1)
                y = layer['y']+dy+13*(1 if k&2 else -1)
                write(71,pos+2*corner,x/1254-.5,'f')
                write(71,pos+2*corner+1,y/1254-.5,'f')
    return bytes(data)


def save_json(path: Path, content: dict) -> None:
    """Write a Cubism manifest."""
    path.write_text(json.dumps(content,indent=2,ensure_ascii=False)+'\n', encoding='utf-8')


def build(name: str, atlas: Image.Image, layers: dict) -> None:
    """Create a self-contained BongoCat gamepad directory."""
    source = V4/name
    target = ROOT/'gamepad'/(name+'_xbox')
    resources = target/'resources'
    resources.mkdir(parents=True,exist_ok=True)
    model = json.loads((source/f'{name}.model3.json').read_text())
    model['Layout'] = {'Width':2.0,'CenterX':0.,'CenterY':0.}
    refs = model['FileReferences']
    refs['Expressions'] = [e for e in refs['Expressions'] if not e['File'].startswith('input_')]
    for e in refs['Expressions'] + sum(refs['Motions'].values(),[]):
        shutil.copyfile(source/e['File'],target/e['File'])
    shutil.copyfile(source/refs['Physics'],target/refs['Physics'])
    info = json.loads((source/refs['DisplayInfo']).read_text())
    info['Parameters'] = [p for p in info['Parameters'] if not p['Id'].startswith('ParamKey')]
    info['Parameters'] += [dict(Id=p,Name=p,GroupId='') for p in PARAMS.values()]
    save_json(target/refs['DisplayInfo'],info)
    texture,controls = refs['Textures']
    (target/texture).parent.mkdir(exist_ok=True)
    shutil.copyfile(source/texture,target/texture)
    atlas.save(target/controls)
    raw = (ROOT.parent/'hyw'/name/refs['Moc']).read_bytes()
    (target/refs['Moc']).write_bytes(rig(raw,layers))
    save_json(target/f'{name}_xbox.model3.json',model)
    (target/'.bongo-cat-mode').write_text('gamepad')
    overlays(resources, False)


def overlays(resources: Path, square: bool) -> None:
    """Vlaina fits overlays to the model, BongoCat fills its wide viewport."""
    blank = Image.new('RGBA', (1254,1254) if square else (1224,708))
    blank.save(resources/'background.png')
    for button,(x,_,label,_) in BUTTONS.items():
        if not label:
            continue
        folder = resources/('left-keys' if x<311 else 'right-keys')
        folder.mkdir(exist_ok=True)
        frame = Image.new('RGBA',(1254,1254))
        tile = controller(button).resize((622,414),Image.Resampling.LANCZOS)
        frame.alpha_composite(tile,(316,829))
        if not square:
            wide = blank.copy()
            wide.alpha_composite(frame.resize((708,708),Image.Resampling.LANCZOS),(258,0))
            frame = wide
        frame.save(folder/(button+'.png'))


def main() -> None:
    """Build both character orientations with a fixed controller orientation."""
    atlas,layers = artwork()
    for name in ('hyw','hyw_mirror'):
        build(name,atlas,layers)


if __name__ == '__main__':
    main()
