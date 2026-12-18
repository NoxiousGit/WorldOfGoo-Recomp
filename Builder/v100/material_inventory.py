"""Offline composition survey. No level list or scene choice compiled into the app."""
import csv,hashlib,io,json,math,zipfile,xml.etree.ElementTree as ET
from pathlib import Path as P
import numpy as np
from PIL import Image
E=P('evidence/v100/rc9');E.mkdir(parents=True,exist_ok=True)
ipa=next(P('.').glob('*.ipa'))
assert hashlib.file_digest(ipa.open('rb'),'sha256').hexdigest()=='0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835'
z=zipfile.ZipFile(ipa);base='Payload/wog.app/'
names={p[len(base):].lower():p[len(base):] for p in z.namelist()if p.startswith(base)}
def xml(p):return ET.fromstring(z.read(base+p).replace(b'& ',b'&amp; '))
def paths(p):
 targets={};prefix='';path=''
 for node in xml(p).iter():
  if node.tag=='SetDefaults':
   prefix=node.get('idprefix','');path=node.get('path','').removeprefix('./').rstrip('/')
  if node.tag=='Image':
   target=(path+'/'+node.get('path','')).lstrip('/')+'.png'
   targets[prefix+node.get('id','')]=names.get(target.lower(),target)
 return targets
globalPaths=paths('properties/resources.xml')
puzzles={r['niveau']:r['groupe']for r in csv.DictReader(open('evidence/v07/couverture.csv',encoding='utf-8-sig'))if r['groupe'].startswith('island')}
data={};files={};unknown=[]
for p in sorted(names.values()):
 if not p.endswith('.scene'):continue
 name=P(p).stem;scene=xml(p)
 other=p[:-6]+'.resrc'
 table=globalPaths| (paths(other) if other.lower() in names else {})
 lo,hi=(float(scene.get(k,'0'))for k in ('minx','maxx'))
 info=data[name]=dict(bounds=[lo,hi],campaign=puzzles.get(name),layers=[],total=0,dynamic=0)
 for e in scene.iter():
  if not e.get('image'):continue
  if e.tag!='SceneLayer':
   info['dynamic']+=1;continue
  info['total']+=1
  path=table.get(e.get('image'))
  if not path or path.lower() not in names:unknown.append((name,e.get('image'),path));continue
  path=names[path.lower()]
  if path not in files:
   raw=z.read(base+path);img=Image.open(io.BytesIO(raw)).convert('RGBA');w,h=img.size
   a=np.asarray(img)[:,:,3]
   def edge(side):
    b=a[:,0 if side==0 else -1]>=220
    r=np.flatnonzero(np.diff(np.r_[0,b,0]))
    return int(max(r[1::2]-r[::2],default=0))
   files[path]=dict(w=w,h=h,opaque=bool(a.min()==255),edges=[edge(0),edge(1)],sha=hashlib.sha256(raw).hexdigest())
  f=files[path];w=f['w'];h=f['h']
  x=float(e.get('x','0'));sx=float(e.get('scalex','1'));rot=float(e.get('rotation','0'))
  if rot or w<96 or max(f['edges'])<12:continue
  ends=[x-w*sx/2,x+w*sx/2];dist=[(lo-t if (i==0)==(sx>0) else t-hi) for i,t in enumerate(ends)]
  exposed=[i for i in [0,1] if f['edges'][i]>=12 and -8<=dist[i]<=440]
  info['layers'].append(dict(image=path,x=x,scale=sx,aspect=abs(sx/float(e.get('scaley','1'))),depth=e.get('depth','0'),ends=ends,dist=dist,exposed=exposed,tile=e.get('tilex','false')))
print('scenes',len(data),'campaign',sum(bool(v['campaign'])for v in data.values()),'layers',sum(v['total']for v in data.values()),'unknown',len(unknown),unknown[:4])
for name,v in data.items():
 show=[f"{P(t['image']).stem}@{','.join(str(k)for k in t['exposed'])}" for t in v['layers'] if t['exposed'] and not files[t['image']]['opaque']]
 if show:print(name,*show[:10])
# Only the exterior of finite, non-tiled layers. An occurrence that is also
# used as an interior join anywhere vetoes that side. No map, button, physics
# attachment, or animation frame is selected by the generated data.
uses={}
for name,s in data.items():
 for t in s['layers']:
  if s['campaign'] and t['tile']=='false' and float(t['depth'])<100:
   uses.setdefault(t['image'],[]).append(t)
def key(p):
 n=14695981039346656037
 for c in p.encode():n=((n^c)*1099511628211)&0xffffffffffffffff
 return n
def sample(a):
 h,w=a.shape
 # Find a short, stable sample of the same material, avoiding the interior.
 # Follow the upper silhouette only where the foot is solid all the way down.
 top=np.argmax(a>=128,axis=0)
 span=min(108,w//4)
 bottom=a[-1,0]>220
 for x in range(1,span+1):
  if np.max(a[:,x])<128 or (bottom and a[-1,x]<220) or abs(top[x]-top[0])>h*.23:
   span=max(8,x-1);break
 xs=np.rint(np.linspace(0,span,13)).astype(int)
 slope=float((top[0]-top[xs[3]])/max(xs[3],1))
 follow=bottom and max(top[xs])<h*.74 and abs(slope)<1.25 and top[0]>0
 if not follow:slope=0
 profile=[float((top[0]-top[i])/h if follow else 0)for i in xs]
 return dict(span=span,curve=profile,slope=slope)
chosen={};lines=[]
for p,items in sorted(uses.items()):
 f=files[p]
 if f['opaque']:continue
 sides=[any(i in t['exposed'] for t in items)for i in (0,1)]
 if not any(sides):continue
 rgba=Image.open(io.BytesIO(z.read(base+p))).convert('RGBA')
 a=np.asarray(rgba)[:,:,3]
 sides=[sample(a if i==0 else a[:,::-1])if on else None for i,on in enumerate(sides)]
 def encode(e):
  if not e:return '{}'
  return '{%d,{%s},%.8ff}'%(e['span'],','.join('%.8ff'%x for x in e['curve']),e['slope'])
 chosen[p]=dict(key=hex(key(p)),sides=sides)
 for aspect in sorted(set(t['aspect'] for t in items if t['exposed'])):
  valid=[e if all(i in t['exposed'] for t in items if abs(t['aspect']-aspect)<.002) else None for i,e in enumerate(sides)]
  if any(valid):lines.append('{0x%016xull,%d,%d,%.8ff,{%s}},'%(key(p),f['w'],f['h'],aspect,','.join(map(encode,valid))))
assert not unknown and len(data)==61 and sum(bool(v['campaign'])for v in data.values())==47
assert len(set(map(key,chosen)))==len(chosen)
print('eligible',len(chosen),'sides',sum(bool(e)for v in chosen.values()for e in v['sides']))
print('not selected',[p for p,ts in uses.items()if not files[p]['opaque']and any(t['exposed']for t in ts)and p not in chosen])
P('v100/rc9/app/edges97.inc').write_text('\n'.join(lines)+'\n')
(E/'inventory.json').write_text(json.dumps(dict(scenes=data,assets=files,unknown=unknown,materials=chosen),indent=1))

