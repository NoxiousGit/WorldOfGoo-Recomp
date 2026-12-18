"""Native-source-only, resumable Vulkan production. No game logic."""
from pathlib import Path as P
import csv,hashlib,io,json,re,subprocess,time,zipfile,os
import cv2,numpy as np
from PIL import Image
import sys
sys.path.insert(0,str(P(__file__).resolve().parent.parent/'v07'))
from recipe import resized
ROOT=P(__file__).resolve().parent.parent
R=P(os.environ.get('WOG_HD_CACHE',ROOT/'work/v100/production'));TOOLS=P(os.environ.get('WOG_HD_TOOLS',ROOT/'work/v100/ai/tools'))
def sha(b):return hashlib.sha256(b).hexdigest()
def main():
 start=time.monotonic();R.mkdir(parents=True,exist_ok=True)
 rows=list(csv.DictReader((ROOT/'evidence/v06/graphics.csv').open(encoding='utf-8-sig')))
 ipa=P(os.environ['WOG_HD_IPA']) if os.environ.get('WOG_HD_IPA') else next(ROOT.glob('*.ipa'))
 with ipa.open('rb')as f:assert hashlib.file_digest(f,'sha256').hexdigest()=='0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835'
 modelhash={m:sha((TOOLS/'models'/f'{m}.bin').read_bytes()+(TOOLS/'models'/f'{m}.param').read_bytes())for m in ['realesrgan-x4plus','realesrgan-x4plus-anime']}
 selected=[];audit=[]
 with zipfile.ZipFile(ipa)as source:
  for r in rows:
   path=r['path'];w,h=int(r['w']),int(r['h']);reason=''
   if not path.startswith('res/')or not path.endswith('.png'):reason='enveloppe ou format technique'
   elif re.search(r'/fonts/|mask|scanlines|shadow|glow|lightshaft|blur|bgburst|/HangLow/bg.png|UtilGooGlobberMom/arm.png',path,re.I):reason='original ou référence artistique préservée'
   elif r['copies_rgba8']!='1':reason='identité de pixels ambiguë'
   elif max(w,h)>2048 or w*h*16>16*1024*1024:reason='limite individuelle'
   if reason:audit.append(dict(path=path,method='original',reason=reason));continue
   atlas=bool(int(r['atlas_quads']or 0));factor=4 if max(w,h)<=128 and not atlas and '/balls/'in path else 2
   if atlas and (w*factor+2>512 or h*factor+2>1024):audit.append(dict(path=path,method='original',reason='limite atlas'));continue
   model='realesrgan-x4plus-anime'if '/balls/'in path and not re.search(r'Beauty|Bomb|Fire|water|fish',path,re.I)else'realesrgan-x4plus'
   if '/2dboyLogo/'in path:
    selected.append(dict(path=path,source=r['sha256'],w=w,h=h,factor=2,model='Atelier',key='',member=r['member']))
    continue
   key=sha((r['sha256']+modelhash[model]+'rgb-expand-alpha-lanczos-coverage-v1'+str(factor)).encode())
   folder=R/model;inp=folder/'native';out=folder/'inferred';inp.mkdir(parents=True,exist_ok=True);out.mkdir(exist_ok=True)
   png=inp/(key+'.png')
   if not png.exists():
    raw=source.read(r['member']);assert sha(raw)==r['sha256'];im=Image.open(io.BytesIO(raw)).convert('RGBA');assert im.size==(w,h)
    a=np.array(im);rgb=a[:,:,:3].copy();alpha=a[:,:,3]
    # Nearest nontransparent source colors prevent black matte fringes.
    if (alpha==0).any()and(alpha>0).any():
     _,labels=cv2.distanceTransformWithLabels(np.uint8(alpha==0),cv2.DIST_L2,5,labelType=cv2.DIST_LABEL_PIXEL)
     colors=rgb[alpha>0];rgb[alpha==0]=colors[(labels[alpha==0]-1).clip(0,len(colors)-1)]
    Image.fromarray(rgb).save(png)
   selected.append(dict(path=path,source=r['sha256'],w=w,h=h,factor=factor,model=model,key=key,member=r['member']))
 for model in modelhash:
  folder=R/model;inp=folder/'native';dest=folder/'inferred'
  pending=[p for p in inp.glob('*.png')if not(dest/p.name).exists()]
  print(model,'pending',len(pending),flush=True)
  for k in range(0,len(pending),24):
   batch=folder/f'batch{k:04d}';batch.mkdir(exist_ok=True)
   for p in pending[k:k+24]:
    target=batch/p.name
    if not target.exists():target.write_bytes(p.read_bytes())
   with (folder/f'batch{k:04d}.log').open('wb')as log:
    subprocess.run([TOOLS/'realesrgan-ncnn-vulkan.exe','-i',batch,'-o',dest,'-m',TOOLS/'models','-n',model,'-s','4','-t','128','-j','1:1:1','-f','png'],stdout=log,stderr=log,check=True)
   for p in pending[k:k+24]:
    with Image.open(dest/p.name)as im:
     with Image.open(p)as native:assert im.size==(native.width*4,native.height*4)
   print(model,min(k+24,len(pending)),'/',len(pending),flush=True)
 with zipfile.ZipFile(ipa)as source:
  final=R/'WorldOfGoo-HD-1.0-RC1.zip';temp=R/'pack.tmp';lines=[];seen=set();total=0
  with zipfile.ZipFile(temp,'w')as z:
   for r in selected:
    if r['model']=='Atelier':
     raw=source.read(r['member']);assert sha(raw)==r['source']
     data=resized(Image.open(io.BytesIO(raw)),r['factor']).tobytes();digest=sha(data);total+=len(data)
     if digest not in seen:z.writestr(zipfile.ZipInfo('objects/'+digest),data,compress_type=zipfile.ZIP_DEFLATED,compresslevel=6);seen.add(digest)
     lines.append('\t'.join(map(str,[r['path'],r['source'],r['w'],r['h'],r['factor'],digest])))
     continue
    with Image.open(R/r['model']/'inferred'/(r['key']+'.png'))as im:rgb=np.array(im.convert('RGB').resize((r['w']*r['factor'],r['h']*r['factor']),Image.Resampling.LANCZOS))
    raw=source.read(r['member']);assert sha(raw)==r['source'];original=Image.open(io.BytesIO(raw)).convert('RGBA');a=np.array(original.getchannel('A').resize((rgb.shape[1],rgb.shape[0]),Image.Resampling.LANCZOS))
    # Tighten only nearly binary sprite silhouettes, preserving soft effects.
    native=np.array(original.getchannel('A'));hard=((native==0)|(native==255)).mean()>.93 and '/balls/'in r['path']
    if hard:a=np.rint(np.clip((a.astype(float)-127.5)*1.12+127.5,0,255)).astype(np.uint8)
    rgba=np.empty((*a.shape,4),np.uint8);rgba[:,:,:3]=((rgb.astype(np.uint16)*a[:,:,None]+127)//255).astype(np.uint8);rgba[:,:,3]=a
    data=rgba.tobytes();digest=sha(data);total+=len(data)
    if digest not in seen:z.writestr(zipfile.ZipInfo('objects/'+digest),data,compress_type=zipfile.ZIP_DEFLATED,compresslevel=6);seen.add(digest)
    lines.append('\t'.join(map(str,[r['path'],r['source'],r['w'],r['h'],r['factor'],digest])))
   z.writestr(zipfile.ZipInfo('index.tsv'),'WOG105-GL1-RGBA8-PM-1\tWorld of Goo HD IA\t1.0\tprivate-local\n'+'\n'.join(lines)+'\n')
  with zipfile.ZipFile(temp)as z:assert z.testzip()is None
  temp.replace(final)
 (R/'hd-keys.tsv').write_text('\n'.join('\t'.join(x.split('\t')[:4])for x in lines)+'\n',encoding='utf8')
 (R/'receipt.json').write_text(json.dumps(dict(selected=selected,original=audit,models=modelhash,seconds=time.monotonic()-start,rgbaBytes=total,zipBytes=final.stat().st_size,sha256=sha(final.read_bytes())),indent=1),encoding='utf8')
 print('COMPLETE',len(lines),total,final.stat().st_size,flush=True)
if __name__=='__main__':main()
