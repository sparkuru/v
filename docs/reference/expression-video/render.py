"""Run from a dedicated directory containing clipN.mp4 and ptsN.csv."""
import csv
import json
import subprocess as sp
from pathlib import Path

labels = json.loads(Path(__file__).with_name("expressions.json").read_text(encoding="utf-8"))
names = list(labels)
cn = list(labels.values())

def ts(t):
 v=round(t*100)
 return f'0:{v//6000:02}:{v//100%60:02}.{v%100:02}'
def compose(i):
 pts=list(csv.reader(Path(f'pts{i}.csv').read_text().splitlines()))
 pts=[tuple(map(int,p)) for p in pts]
 assert len(pts)>100 and pts[-1][0]>8450
 print(i,names[i],len(pts),flush=True)
 lines=['''[Script Info]
ScriptType: v4.00+
PlayResX: 1600
PlayResY: 1000
[V4+ Styles]
Format: Name,Fontname,Fontsize,PrimaryColour,SecondaryColour,OutlineColour,BackColour,Bold,Italic,Underline,StrikeOut,ScaleX,ScaleY,Spacing,Angle,BorderStyle,Outline,Shadow,Alignment,MarginL,MarginR,MarginV,Encoding
Style: D,DejaVu Sans,32,&HFFFFFF,&HFFFFFF,&H000000,&H000000,0,0,0,0,100,100,0,0,1,0,0,7,0,0,0,1
[Events]
Format: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text''']
 def add(x,y,s,sz=28,color='FFFFFF',font='DejaVu Sans',bold=0,a=0,b=8.6,opts=''):
  lines.append(f'Dialogue: 0,{ts(a)},{ts(b)},D,,0,0,0,,{{\\pos({x},{y})\\fs{sz}\\fn{font}\\b{bold}\\c&H{color}&{opts}}}{s}')
 add(942,38,'HYW   /   2.1.0',24,'EFCCBE',bold=1)
 add(1410,38,f'{i+1:02}   /   {len(names):02}',24,'EFCCBE',bold=1)
 add(938,83,cn[i],52,'FFFFFF','WenQuanYi Zen Hei',1)
 add(938+len(cn[i])*52+24,94,names[i],36,'E7CECC')
 add(942,706,'鼠标位置',30,'FFFFFF','WenQuanYi Zen Hei')
 add(942,757,'POINTER',20,'EFCCBE',bold=1)
 add(942,847,'2780 × 1518',23,'E7CECC')
 add(942,885,'BongoCat  /  dev',22,'E7CECC')
 for k in range(258):
  a=k/30;b=(k+1)/30
  _,x,y=min(pts,key=lambda p:abs(p[0]-a*1000-80))
  px=1145+round(394*x/2780);py=706+round(216*y/1518)
  add(px-11,py-11,'m 11 0 b 17 0 22 5 22 11 b 22 17 17 22 11 22 b 5 22 0 17 0 11 b 0 5 5 0 11 0',a=a,b=b,color='79C3FF',opts=r'\p1')
  add(900,992,f'm 0 0 l {round(700*(k+1)/258)} 0 {round(700*(k+1)/258)} 8 0 8',a=a,b=b,color='DFAAC7',opts=r'\p1')
 Path(f'{i}.ass').write_text('\n'.join(lines)+'\n')
 vf=f"""[0:v]split=2[l][r];[l]crop=900:1000:16:0,pad=1600:1000:0:0:color=0x282238,
drawbox=x=1144:y=705:w=396:h=218:color=0x50445F:t=fill,
drawbox=x=1341:y=706:w=2:h=216:color=0x756585:t=fill,
drawbox=x=1145:y=813:w=394:h=2:color=0x756585:t=fill[base];
[r]crop=416:320:342:236,scale=598:460:flags=lanczos[face];
[base][face]overlay=942:180,ass={i}.ass,format=yuv420p""".replace('\n','')
 sp.run(['ffmpeg','-v','error','-y','-i',f'clip{i}.mp4','-filter_complex',vf,'-c:v','libx264','-threads','6','-preset','veryfast','-crf','16','-an',f'part{i}.mp4'],check=True)

ref=None
meta=';FFMETADATA1\n'
for i in range(len(names)):
 pts=[list(map(int,x)) for x in csv.reader(Path(f'pts{i}.csv').read_text().splitlines())]
 path=[min(pts,key=lambda x:abs(x[0]-950-j*800))[1:] for j in range(10)]
 if ref is None:ref=path
 assert path==ref,(i,path)
 compose(i)
 n=int(sp.check_output(['ffprobe','-v','error','-show_entries','stream=nb_frames','-of','csv=p=0',f'part{i}.mp4']))
 if n!=258:
  assert 255<=n<258
  sp.run(['ffmpeg','-v','error','-y','-i',f'part{i}.mp4','-vf','tpad=stop_mode=clone:stop_duration=0.2','-frames:v','258','-c:v','libx264','-crf','15','-preset','veryfast','fixed.mp4'],check=True)
  Path('fixed.mp4').replace(f'part{i}.mp4')
 meta+=f'[CHAPTER]\nTIMEBASE=1/1000\nSTART={i*8600}\nEND={(i+1)*8600}\ntitle={cn[i]} - {names[i]}\n'
Path('chapters.txt').write_text(meta)
Path('list.txt').write_text(''.join(f"file 'part{i}.mp4'\n" for i in range(len(names))))
out='hyw-expressions.mp4'
sp.run(['ffmpeg','-v','error','-y','-f','concat','-safe','0','-i','list.txt','-i','chapters.txt','-map','0:v','-map_chapters','1','-metadata','title=hyw 2.1.0 · 表情与鼠标跟随对比','-c','copy','-movflags','+faststart',out],check=True)
info=json.loads(sp.check_output(['ffprobe','-v','error','-show_chapters','-show_streams','-of','json',out]))
print('chapters',len(info['chapters']),info['streams'][0]['duration'],info['streams'][0]['nb_frames'])
assert len(info['chapters'])==len(names) and int(info['streams'][0]['nb_frames'])==258*len(names)
sp.run(['ffmpeg','-v','error','-y','-i',out,'-vf',f"select='eq(mod(n,258),24)',crop=598:460:942:180,scale=244:188,tile=4x{(len(names)+3)//4}:nb_frames={len(names)}:color=black",'-frames:v','1','summary.jpg'],check=True)
