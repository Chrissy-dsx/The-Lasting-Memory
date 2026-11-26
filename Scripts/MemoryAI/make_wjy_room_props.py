"""Generate original, lightweight supplemental props as self-contained GLB files."""
from pathlib import Path
from collections import defaultdict
import json, math, struct

OUT = Path(__file__).resolve().parents[2]/'Saved/WJYNewRooms/made'
OUT.mkdir(parents=True,exist_ok=True)
P = {
 'white':(.83,.82,.77),'dark':(.032,.040,.047),'glass':(.035,.085,.13),
 'blue':(.084,.27,.52),'silver':(.46,.48,.50),'mint':(.31,.57,.48),
 'oak':(.51,.28,.12),'walnut':(.21,.102,.048),'cloth':(.67,.45,.31),
 'ivory':(.86,.78,.63),'grey':(.41,.45,.45),'red':(.61,.09,.06),
 'green':(.15,.42,.25),'yellow':(.76,.48,.10),'lit':(.48,.68,.82),
 'cream':(.83,.64,.38),'ink':(.12,.19,.25),'pink':(.58,.32,.32)}
M={}
def begin(): M.clear()
def face(key, *pts):
 M.setdefault(key,[]).append(pts)
def box(x,y,z,w,d,h,c):
 a,b=x-w/2,x+w/2; k,l=y-d/2,y+d/2; t=z+h
 pts=[(a,k,z),(b,k,z),(b,l,z),(a,l,z),(a,k,t),(b,k,t),(b,l,t),(a,l,t)]
 for q in [(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]:face(c,*(pts[i] for i in q))
def tube(x,y,z,rx,ry,h,c,top=None,n=24):
 if top is None:top=1
 low=[(x+rx*math.cos(i*2*math.pi/n),y+ry*math.sin(i*2*math.pi/n),z) for i in range(n)]
 up=[(x+top*(p[0]-x),y+top*(p[1]-y),z+h) for p in low]
 for i in range(n):
  j=(i+1)%n;face(c,low[i],low[j],up[j],up[i]);face(c,(x,y,z),low[j],low[i]);face(c,(x,y,z+h),up[i],up[j])
def save(name):
 raw=bytearray();views=[];acc=[];prims=[];materials=[]
 def add(arr,kind,target):
  offset=len(raw);raw.extend(struct.pack('<'+'f'*len(arr),*arr))
  views.append({'buffer':0,'byteOffset':offset,'byteLength':len(arr)*4,'target':target})
  v={'bufferView':len(views)-1,'componentType':5126,'count':len(arr)//3,'type':kind}
  if len(acc)%2==0:v.update(min=[min(arr[i::3]) for i in range(3)],max=[max(arr[i::3]) for i in range(3)])
  acc.append(v);return len(acc)-1
 for key, polys in M.items():
  pos=[];nor=[]
  for poly in polys:
   for i in range(1,len(poly)-1):
    a,b,c=[(p[0]*.01,p[2]*.01,p[1]*.01) for p in [poly[0],poly[i+1],poly[i]]]
    u=[b[j]-a[j] for j in range(3)];v=[c[j]-a[j] for j in range(3)]
    n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]]
    d=max(1e-12,math.sqrt(sum(q*q for q in n)));pos.extend((*a,*b,*c));nor.extend([q/d for q in n]*3)
  p=add(pos,'VEC3',34962);n=add(nor,'VEC3',34962)
  materials.append({'name':'M_'+key,'pbrMetallicRoughness':{'baseColorFactor':[*P[key],1],'metallicFactor':.5 if key=='silver' else 0,'roughnessFactor':.28 if key in ('glass','silver','lit') else .66},'doubleSided':True})
  prims.append({'attributes':{'POSITION':p,'NORMAL':n},'material':len(materials)-1})
 g={'asset':{'version':'2.0','generator':'PCG1 WJY rooms'},'scene':0,'scenes':[{'nodes':[0]}],'nodes':[{'name':name,'mesh':0}],'meshes':[{'name':name,'primitives':prims}],'buffers':[{'byteLength':len(raw)}],'bufferViews':views,'accessors':acc,'materials':materials}
 data=json.dumps(g,separators=(',',':')).encode();data+=b' '*((-len(data))%4)
 file=OUT/(name+'.glb');file.write_bytes(struct.pack('<4sII',b'glTF',2,28+len(data)+len(raw))+struct.pack('<I4s',len(data),b'JSON')+data+struct.pack('<I4s',len(raw),b'BIN\0')+raw)
 return str(file)
manifest={}
def done(name):manifest[name]=save(name)
def legs(w,d,h,c='oak',s=4):
 for x in (-w/2+s,w/2-s):
  for y in (-d/2+s,d/2-s):box(x,y,0,s,s,h,c)

for key,w,d in [('smartphone',7.7,15.4),('tablet',17,24.5)]:
 begin();box(0,0,0,w,d,.88,'silver');box(0,0,.88,w-.32,d-.32,.07,'dark');box(0,0,.95,w-.75,d-1.4,.022,'glass')
 box(0,-d*.34,.972,w*.72,d*.18,.011,'lit')
 for row in range(3):
  for col in range(3):box((col-1)*w*.22,(-.10+row*.15)*d,.97,w*.15,d*.09,.02,('mint','blue','ivory','red')[(col+row)%4])
 tube(0,d/2-.5,.94,.16,.16,.06,'dark',n=12);done(key)
begin();box(0,0,0,21,8,2.8,'white')
for i in range(7):
 x=(i-3)*2.86;box(x,0,2.8,2.63,7.45,.5,('mint','blue','lit')[i%3]);box(x,-3.8,2.3,1.1,.8,.6,'grey')
done('pillbox')
begin();legs(150,205,22,'oak',6);box(0,0,19,150,205,12,'oak');box(0,0,31,146,201,22,'white')
box(0,94,18,150,14,78,'oak');box(0,88,68,139,5,20,'cloth');box(0,-18,53,147,145,8,'mint')
for x in [-35,35]:box(x,68,53,58,39,10,'ivory')
box(0,-56,61,148,37,3,'ivory');done('bed')
begin();box(0,0,0,65,66,8,'dark');box(0,2,8,65,63,162,'silver');box(0,-31,8,64,5,57,'white');box(0,-31,66,64,5,104,'white')
for z in (27,80):box(24,-35,z,3,3,32,'silver')
box(-13,-34,116,13,1.1,17,'dark');box(-13,-34.6,120,10,.2,2,'lit')
for i in range(4):box(-13,-34.6,118-i,7,.2,.35,'blue')
done('fridge')
begin();tube(0,0,0,15,13,2,'dark');tube(0,0,2,16,14,17,'ivory');tube(0,0,19,16,14,3,'white',.92)
box(0,0,22,9,5,2,'grey');box(0,-12.8,6,15,3,8,'dark')
box(0,-14.4,11,7,.2,2,'lit')
for x in (-4,0,4):box(x,-14.5,7,2,.35,1,'white')
done('rice_cooker')
begin();tube(0,0,0,16,16,5,'grey');tube(0,0,5,16.5,16.5,54,'white',.94);tube(0,0,59,15.5,15.5,1.5,'grey')
for j in range(9):
 for i in range(22):
  a=i*math.tau/22;tube(16.36*math.cos(a),16.36*math.sin(a),9+2*j,.45,.45,.58,'grey',n=8)
for x in range(-10,11,4):box(x,0,60.5,1,21,0.25,'dark')
tube(0,-12,60.5,1.4,1.4,.25,'lit');done('air_purifier')
begin();legs(49,52,46,'oak',3.5);box(0,0,43,49,50,5,'oak');box(0,-1,48,45,46,4,'cloth')
for x in (-21,21):box(x,22,49,4,5,45,'oak')
box(0,22,72,44,6,21,'cloth');done('dining_chair')
begin();legs(54,46,53,'walnut');box(0,0,18,49,41,3,'oak');box(0,0,53,54,46,5,'oak');done('side_table')
begin();box(0,0,0,176,58,9,'dark');box(0,0,9,180,60,77,'ivory')
for i in range(3):
 x=(i-1)*59.7;box(x,-30.3,13,58,2,69,'mint' if i==0 else 'white');box(x,-32,73,17,2,2,'silver')
box(0,0,86,180,62,4,'grey');box(54,0,89.8,45,34,.6,'silver');box(54,0,90.4,35,25,.2,'dark')
tube(54,20,90,2,2,24,'silver');box(54,11,112,4,20,3,'silver');done('kitchen_counter')
begin();tube(0,0,0,10,9,3,'oak');tube(0,0,3,1.7,1.7,32,'silver');tube(0,-4,32,13,11,12,'ivory',.62);tube(0,-4,31.8,12,10,.3,'lit');done('desk_lamp')
begin();box(0,0,0,55,25,2.2,'dark');box(0,3,2,8,7,15,'dark');box(0,1,14,128,7,73,'dark')
box(0,-2.8,15,125,.55,70,'glass');box(0,-3.15,26,124,.08,13,'ink')
box(36,-3.20,63,24,.08,10,'blue');box(-39,-3.2,18,44,.09,2,'lit')
tube(62,-2,14,.8,.8,.4,'mint',n=12);done('flat_tv')
begin();box(0,0,0,120,41,12,'walnut');box(0,0,12,120,41,3,'oak')
for x in [-48,48]:box(x,0,15,15,37,48,'walnut')
box(0,0,63,130,48,5,'oak');box(0,-21,55,115,5,8,'walnut')
box(0,0,68,47,22,3,'dark');box(-13,0,71,13,13,19,'dark');box(0,0,86,31,12,7,'dark')
tube(13,0,75,7,6,16,'silver',n=28);box(-3,-3,71,20,9,5,'dark');tube(-6,-5,71,.45,.45,7,'silver')
box(22,0,68,13,20,1.4,'silver');done('sewing_table')
begin();box(0,0,0,65,43,3,'walnut');box(0,0,3,61,38,42,'grey');box(0,0,45,64,41,3,'dark')
for i in range(5):box(0,-20,11+4*i,42,1.4,1,'dark')
tube(22,-10,48,6,6,2,'silver');tube(-17,-4,48,12,12,2,'dark');done('coal_stove')
begin();legs(140,66,69,'oak',5);box(0,0,69,140,66,5,'oak');box(38,0,48,54,60,21,'ivory');box(38,-30,52,17,3,2,'silver');done('work_desk')
(OUT.parent/'made_manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8')
print('GENERATED',len(manifest))

