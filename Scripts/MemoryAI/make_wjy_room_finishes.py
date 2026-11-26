"""Generate original floor and textile finishes; 0–1 linear palette in the layouts."""
import importlib.util, random, math
from pathlib import Path
from PIL import Image,ImageDraw
script=Path(__file__).resolve().parent
stage=script.parents[1]/'Saved/WJYNewRooms/finishes';stage.mkdir(parents=True,exist_ok=True)
rooms={}
for n in ['wjy_youth_layouts','wjy_modern_layouts']:
 spec=importlib.util.spec_from_file_location(n,script/(n+'.py'));m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);rooms.update(m.ROOMS)
def rgb(p):return tuple(round(255*max(0,min(1,v))**(1/2.2)) for v in p)
def tint(p,f):return tuple(max(0,min(255,round(v*f))) for v in p)
S=768
for n,r in rooms.items():
 _,base,acc=map(rgb,r['palette']);rng=random.Random(n*150)
 wood=n in (5,7,8,9,12)
 tile=n in (6,10)
 pic=Image.new('RGB',(S,S),base);draw=ImageDraw.Draw(pic)
 if wood:
  dy=24 if n in (5,7) else 32 if n==8 else 48
  dx=128 if n!=12 else 96
  for y in range(0,S,dy):
   shift=rng.randrange(dx)
   for x in range(-shift,S,dx):
    tone=tint(base,rng.uniform(.73,1.12));draw.rectangle((x,y,x+dx-2,y+dy-2),fill=tone)
    draw.line((x+2,y+1,x+dx-3,y+1),fill=tint(tone,1.09))
    for _ in range(15):
     xx=x+rng.randrange(dx-4);yy=y+rng.randrange(2,dy-2)
     draw.line((xx,yy,min(x+dx-3,xx+rng.randrange(4,45)),yy),fill=tint(tone,rng.uniform(.85,1.10)))
 elif tile:
  ds=32 if n==6 else 48
  for y in range(0,S,ds):
   for x in range(0,S,ds):
    f=(.83 if (x//ds+y//ds)%2 else 1.05) if n==6 else rng.uniform(.86,1.1)
    t=tint(base,f);draw.rectangle((x+1,y+1,x+ds-2,y+ds-2),fill=t)
    draw.line((x+1,y+1,x+ds-2,y+1),fill=tint(t,1.13))
 else:
  for _ in range(11500):
   x=rng.randrange(S);y=rng.randrange(S);a=rng.randint(1,3)
   draw.ellipse((x,y,x+a,y+a),fill=tint(base,rng.uniform(.7,1.19)))
 pic.save(stage/f'T_Room{n}_Floor.png')
 rimg=Image.new('RGB',(384,384),tint(acc,.76));rd=ImageDraw.Draw(rimg)
 for pad in (10,20,29):rd.rectangle((pad,pad,383-pad,383-pad),outline=tint(acc,1.28 if pad==20 else .5),width=4)
 for y in range(38,350,4):
  c=tint(acc, .89+ rng.random()*.13);rd.line((35,y,348,y),fill=c)
 for y in range(57,340,36):
  for x in range(58+(y//36%2)*12,340,36):
   if n<9:rd.polygon([(x,y-6),(x+8,y),(x,y+6),(x-8,y)],outline=tint(acc,1.27),width=2)
   else:rd.line((x-4,y,x+7,y),fill=tint(acc,1.19),width=2)
 rimg.save(stage/f'T_Room{n}_Rug.png')
