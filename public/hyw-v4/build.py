"""Build both hyw runtime variants from the original v5 MOC section layout."""
import json
import shutil
import struct
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).parent
ART = ROOT/'art'
ATLAS = 2048
# Root meshes in the original hyw export. Keep existing parameter bindings.
SLOTS = dict(keyboard=58, mouse=60, Q=59, W=61, E=63, A=65, S=67, D=69,
             Space=71, MouseLeft=73, MouseRight=75, Shift=77, Ctrl=79, Alt=81,
             Tab=62, R=64, F=66)


def pack_atlas() -> tuple[Image.Image, dict]:
    """Pack the controls with transparent gutters for bilinear sampling."""
    atlas = Image.new('RGBA', (ATLAS, ATLAS))
    layers = {}
    x = y = bottom = 10
    for layer in json.loads((ART/'layers.json').read_text()):
        image = Image.open(ART/layer['file'])
        if x + image.width + 10 > ATLAS:
            x, y = 10, bottom
        assert y + image.height < ATLAS
        atlas.paste(image, (x, y))
        layers[SLOTS[Path(layer['file']).stem]] = (layer, x, y)
        x += image.width + 16
        bottom = max(bottom, y+image.height+16)
    return atlas, layers


def compile_model(raw: bytes, layers: dict) -> bytes:
    """Reuse the indicator slots, leaving the existing character rig untouched."""
    offsets = list(struct.unpack_from('<480I', raw, 64))
    offsets = offsets[:offsets.index(0)] + [len(raw)]
    sections = [bytearray(raw[a:b]) for a,b in zip(offsets, offsets[1:])]
    if raw[:6] != b'MOC3\x05\0' or struct.unpack_from('<15I',sections[0]) != (
            5,20,19,1,87,48,5,1054,27,214,219488,45,31,35,298):
        raise ValueError('Expected original hyw model layout')

    def get(section: int, index: int) -> int:
        return struct.unpack_from('<i', sections[section], index*4)[0]

    def put(section: int, index: int, *values: float, fmt: str = 'i') -> None:
        data = struct.pack('<'+fmt*len(values), *values)
        start = index*struct.calcsize(fmt)
        assert start <= len(sections[section])
        sections[section][start:start+len(data)] = data

    # Parameter descriptors, one 0..1 binding per added control. Reuse the
    # first two key values (0 and 1) in the shared key position table.
    for j, key in enumerate(('Tab','R','F')):
        for section in [49,*range(51,58),102,103,104,114,115,116]:
            size = 8 if section in (49,102) else 4
            sections[section][(48+j)*size:(49+j)*size] = sections[section][:size]
        put(50,48+j,('ParamKey'+key).encode(),fmt='64s')
        put(56,48+j,35+j)
        put(75,35+j,0)
        put(76,35+j,2)
        put(72,45+j,35+j)
        put(73,31+j,45+j)
        put(74,31+j,1)
        put(34,SLOTS[key],31+j)
        put(35,SLOTS[key],214+2*j)
        put(36,SLOTS[key],2)
    for field, count in [(5,51),(9,220),(11,48),(12,34),(13,38)]:
        put(0,field,count)
    for slot in range(58,87):
        assert get(40,slot)==-1 and sections[33][64*slot:64*slot+12]==b'ArtMeshImage'
        if slot not in layers:
            put(68,get(35,slot),0.,fmt='f')
            continue
        layer, u, v = layers[slot]
        x,y,w,h = (layer[k] for k in ('x','y','w','h'))
        # MOC stores positions in model units with positive Y down.
        corners = [(0,0),(w,0),(w,h),(0,h)]
        pos = [c/1254-.5 for dx,dy in corners for c in (x+dx,y+dy)]
        uv = [c/ATLAS for dx,dy in corners for c in (u+2*dx,v+2*dy)]
        put(41,slot,1)
        put(43,slot,4)
        put(46,slot,6)
        put(78,get(44,slot),*uv,fmt='f')
        put(79,get(45,slot),0,2,1,0,3,2,fmt='h')
        base = get(35,slot)
        for n in range(get(36,slot)):
            form = base+n
            if form >= 214:
                put(70,form,get(70,{62:179,64:182,66:185}[slot]))
            put(71,get(70,form),*pos,fmt='f')
            put(68,form,float(n if layer['param'] else 1),fmt='f')
            put(69,form,970. if layer['param'] else 960.,fmt='f')
    output = bytearray(raw[:offsets[0]])
    for i, block in enumerate(sections):
        struct.pack_into('<I',output,64+i*4,len(output))
        output.extend(block)
        output.extend(bytes(-len(output)%64))
    return bytes(output)


def main() -> None:
    """Write the runtime and register the second atlas."""
    atlas, layers = pack_atlas()
    for name in ('hyw','hyw_mirror'):
        source = ROOT.parent/'hyw'/name
        target = ROOT/name
        texture = Path(name+'.4096')/'texture_00.png'
        (target/texture.parent).mkdir(exist_ok=True)
        shutil.copyfile(source/texture,target/texture)
        atlas.save(target/texture.with_name('texture_01.png'))
        moc = name+'.moc3'
        (target/moc).write_bytes(compile_model((source/moc).read_bytes(),layers))
        path = target/(name+'.model3.json')
        model = json.loads(path.read_text())
        model['FileReferences']['Textures'] = [str(texture),str(texture.with_name('texture_01.png'))]
        path.write_text(json.dumps(model,indent=2)+'\n')


if __name__ == '__main__':
    main()
