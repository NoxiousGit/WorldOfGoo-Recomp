from pathlib import Path as P
import zipfile,re,json,hashlib,xml.etree.ElementTree as ET
ipa=next(P().glob('*.ipa'))
with ipa.open('rb')as f:assert hashlib.file_digest(f,'sha256').hexdigest()=='0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835'
z=zipfile.ZipFile(ipa);changes={};out=[]
for name in ['properties/text.xml','res/scenes/GameMenu.scene']:
 b=z.read('Payload/wog.app/'+name);s=b.decode('utf8')
 if name.endswith('text.xml'):
  s=s.replace('id="SKIP_BUTTON_TEXT"','id="SKIP_BUTTON_TEXT" fr="passer le niveau"').replace('fr="finir niveau"','fr="quitter le niveau"')
  s=re.sub(r'(<string id="OCD_CRITERIA_BUTTON_TEXT"[\s\S]*?fr=")OCD(")',r'\1Défi bonus\2',s,count=1)
 else:
  s=s.replace('scalex="1.00" scaley="1.00"','scalex="1.35" scaley="1.35"')
  s=re.sub(r'y="([-0-9.]+)"',lambda m:'y="%.4f"'%(float(m[1])*1.15),s)
  a=ET.fromstring(b);c=ET.fromstring(s)
  assert [n.get('onclick')for n in a.iter('button')]==[n.get('onclick')for n in c.iter('button')]
 value=s.encode();changes[name]=dict(original=hashlib.sha256(b).hexdigest(),modified=hashlib.sha256(value).hexdigest())
 out.append('if(!strcmp(rel,"'+name+'")){ static const unsigned char data[]={'+','.join(map(str,value))+'};return fmemopen((void*)data,sizeof data,"rb");}')
P('v100/rc9/app/resource98.hpp').write_text('// Presentation metadata only. Original action bindings and resource selection retained.\nstatic FILE* resource98(const char*rel){\n'+ '\n'.join(out)+'\nreturn nullptr;\n}\n')
P('evidence/v100/rc9/resource-diff.json').write_text(json.dumps(changes,indent=2))
