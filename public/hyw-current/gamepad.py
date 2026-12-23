"""Build the matching controller variants from the finished 2.1 portrait."""
import json
from pathlib import Path
import struct
import sys
from zipfile import ZipFile, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / 'hyw-xbox'))
import build as xbox

# BongoCat publishes aggregate hand state separately from cap clicks.
HANDS = {0:'CatParamLeftHandDown',1:'CatParamRightHandDown',
         2:'CatParamStickShowLeftHand',4:'CatParamStickShowRightHand'}
# The portrait camera displays a 316px square in the 612 x 354 host frame.
PAD_SIZE = 632
OUT = ROOT.parents[1] / 'dist' / 'hyw-2.1.0'
OUT.mkdir(parents=True, exist_ok=True)


def controller_rig(name, source, layers):
    # Only graft the five controls. The portrait's keyforms extend beyond
    # the older rig, so never replace its entire position or binding table.
    template = xbox.V4_BUILD.compile_model((ROOT.parent/'hyw'/name/(name+'.moc3')).read_bytes(), layers)
    data = bytearray(source)
    def offsets(buf):
        return struct.unpack_from('<480I',buf,64)
    old, new = offsets(template), offsets(data)
    def read(s, i):
        return struct.unpack_from('<i',data,new[s]+4*i)[0]
    def copy(s, start, size):
        data[new[s]+start:new[s]+start+size] = template[old[s]+start:old[s]+start+size]
    assert read(0,5)==61 and read(0,4)==87
    for slot in layers:
        assert read(43,slot)==4 and read(46,slot)==6 and read(41,slot)==1
        copy(78,4*read(44,slot),32)
        copy(79,2*read(45,slot),12)
        for k in range(read(35,slot),read(35,slot)+read(36,slot)):
            for s in (68,69):
                copy(s,4*k,4)
            copy(71,4*read(70,k),32)
    result=bytearray(xbox.rig(data,layers,prepared=True))
    for index,name in HANDS.items():
        offset=new[50]+64*index
        assert result[offset:offset+11]==b'ParamUnused'
        struct.pack_into('<64s',result,offset,name.encode())
    return bytes(result)


def variant(name):
    source = ROOT/(name+'-2.1.0')
    target = ROOT/'gamepad'/(name+'_xbox-2.1.0')
    target.mkdir(parents=True,exist_ok=True)
    def load(file):
        return json.loads((source/file).read_text())
    def save(file,obj):
        xbox.save_json(target/file,obj)
    setting = name+'_xbox.model3.json'
    model = load(name+'.model3.json')
    refs = model['FileReferences']
    refs['Expressions'] = [e for e in refs['Expressions'] if not e['Name'].startswith('Input')]
    assert len(refs['Expressions'])==13
    atlas,layers = xbox.artwork(name)
    (target/refs['Moc']).write_bytes(controller_rig(name,(source/refs['Moc']).read_bytes(),layers))
    for file in refs['Textures']+[e['File'] for e in refs['Expressions']]:
        (target/file).parent.mkdir(exist_ok=True)
        if file==refs['Textures'][1]:
            atlas.save(target/file)
        else:
            (target/file).write_bytes((source/file).read_bytes())
    remap = {k:v for k,v in xbox.POSE_IDS.items() if k!='ParamAngleZ'}
    for group in refs['Motions'].values():
        for item in group:
            motion=load(item['File'])
            for curve in motion['Curves']:
                if curve['Target']=='Parameter':
                    curve['Id']=remap.get(curve['Id'],curve['Id'])
            save(item['File'],motion)
    physics=load(refs['Physics'])
    for chain in physics['PhysicsSettings']:
        for entry in chain['Input']:
            key=entry['Source']['Id']
            if key in ('ParamAngleX','ParamBodyAngleX'):
                entry['Source']['Id']='CatParamStickRX'
            elif key=='ParamAngleY':
                entry['Source']['Id']='CatParamStickRY'
                entry['Reflect']=not entry['Reflect']
            else:
                entry['Source']['Id']=remap.get(key,key)
    save(refs['Physics'],physics)
    info=load(refs['DisplayInfo'])
    params=[p for p in info['Parameters'] if not p['Id'].startswith('ParamKey')]
    for p in params:
        p['Id']=remap.get(p['Id'],p['Id'])
    info['Parameters']=params+[dict(Id=k,Name=k,GroupId='') for k in (*xbox.PARAMS.values(),*HANDS.values())]
    save(refs['DisplayInfo'],info)
    save(setting,model)
    save('.bongo-cat-package.json',dict(schemaVersion=1,directory='.',adapter='.',setting=setting,mode='gamepad'))
    (target/'.bongo-cat-mode').write_text('gamepad')
    resources=target/'resources'
    resources.mkdir(exist_ok=True)
    xbox.overlays(resources,False,name,viewport=PAD_SIZE)
    return target


if __name__=='__main__':
    with ZipFile(OUT/'hyw-xbox-2.1.0.zip','w',ZIP_DEFLATED) as archive:
        for name in ('hyw','hyw_mirror'):
            for file in sorted(variant(name).rglob('*')):
                if file.is_file():
                    archive.write(file,file.relative_to(ROOT))
    # Retain gamepad/ for the path-based importer. In the portable app
    # custom models are direct children and use their package manifests.
    for label in ('mirror','all'):
        with ZipFile(OUT/('hyw-'+label+'-2.1.0.zip'),'w',ZIP_DEFLATED) as bundle:
            for filename in ('hyw-2.1.0.zip','hyw-xbox-2.1.0.zip'):
                with ZipFile(OUT/filename) as source:
                    for entry in source.namelist():
                        if label=='all' or entry.startswith('hyw_mirror-'):
                            bundle.writestr(entry,source.read(entry))
    with ZipFile(OUT/'hyw-all-2.1.0.zip') as source:
        assert source.testzip() is None
        from PIL import Image
        for name in ('hyw','hyw_mirror'):
            folder=ROOT/'gamepad'/(name+'_xbox-2.1.0')/'resources'
            files=list(folder.glob('*/*.png'))
            assert {p.stem for p in files}=={k for k,v in xbox.BUTTONS.items() if v[2]}
            for file in files:
                x,y,*_=xbox.BUTTONS[file.stem]
                cx=612+(xbox.pad_x(name)+x-627)*PAD_SIZE/1254
                cy=354+(xbox.PAD_Y+y-627)*PAD_SIZE/1254
                with Image.open(file) as im:
                    assert im.size==(1224,708)
                    l,t,r,b=im.getbbox()
                    assert l<cx<r and t<cy<b,file
