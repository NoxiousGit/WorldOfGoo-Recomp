"""Finite B-based recipe, local IPA only. No filter on scanlines, glows or fonts."""
from pathlib import Path as P
import io,re,sys,csv,hashlib,json,zipfile,collections
from PIL import Image
import numpy as np
sys.path.append(str(P('v07').resolve()))
from recipe import resized
E=P('evidence/v09');out=P('release/candidates/0.9/Atelier-105-Etendu.zip')
B=P('release/candidates/0.7/Atelier-105.zip')
def sha(x):return hashlib.sha256(x).hexdigest()
def rows(f):return list(csv.DictReader(open('evidence/'+f+'.csv',encoding='utf-8-sig')))
def save(p,r):
 with (E/p).open('w',newline='',encoding='utf-8-sig')as f:w=csv.DictWriter(f,fieldnames=r[0]);w.writeheader();w.writerows(r)
def select(export=True):
 sources=rows('v08/sources');pairs=rows('v08/multi');families=rows('v08/familles');before=rows('v08/pixels07');cost=rows('v08/ablation')
 assert len(pairs)==141 and sum(not int(q['outside1'])for q in pairs)==35 and len(before)==47 and len(cost)==10
 d={r['path']:r for r in rows('v06/graphics')}
 seen=collections.defaultdict(set)
 for r in sources:
    for p in r['images'].split(' | '):seen[p].add(r['niveau'])
 a=collections.Counter(r['name'] for r in pairs if not int(r['outside1']))
 base={r['path']for r in json.loads(P('evidence/v07/palette.json').read_text())}
 featured='pipeCap_closed_ISH pipe_horiz_ISH pipe_bend_bl_ISH pipe_bend_br_ISH pipe_bend_tr_ISH pipe_bend_tl_ISH signpost_ish signpostPole_ish pterminalMonitor_up pterminalPole momBbBlack momBbPolesBlack ish_bush ish_tree gearBallbuster MachineWheel1Small OCD_flagIsh'.split()
 shared='signpostPole_gray signpostPole_brown sign_yield pipeCap_closed_Beauty pipe_horiz_Beauty screw1 gearDetach wheel2black spikeGray_group spikeBlack_group bush_leafy_1b_black pipe_horiz_Black'.split()
 picked={
 'HelloWorld':'main1 main2','BulletinBoardSystem':'main_02 main_03 main_04 main_09 main_12 main_15 main_18 main_19 pupil',
 'GrapeVineVirus':'main_04 main_07 sign','GraphicProcessingUnit':'boygirl bushes layer main platform trees',
 'MOM':'MOM_icon_up gameWindow uiBar uiConsole','TheServer':'platform row1 server',
 'Deliverance':'binL binR pipe2 pipe3 shaftMainL shaftMainR upperGround wiroot1 wiroot2',
 'AB3':'Alice Bob c1 c2 c3 c4 cSupport1 cliffL cliffR','RoadBlocks':'pl pm pr',
 'Chain':'head post ground cliffLeft cliffRight',
 'GeneticSortingMachine':'channel_12 channel_16 jet hairSeg main_15 main_17 main_21 main_24 main_27 main_30 main_35 main_38 main_41 main_44 main_47 main_52 main_53 main_55',
 'UpperShaft':'main_01 main_03 main_04 main_06 rafter',
 'Tumbler':'Wheel00 Wheel01','FlyingMachine':'barBig barLittle','FistyReachesOut':'Fisty_arm Fisty_eye Fisty_body Fisty_leg',
 'ImpaleSticky':'main_mid','IvyTower':'ground','BeautyAndTheTentacle':'post1 post2 wires2','BeautySchool':'beautyStick main_03 main_04',
 'BlusteryDay':'leaf1 windmillPropeller windmillBase','Drool':'main_02 main_04','Whistler':'platform pipe','FlyAwayLittleOnes':'tongue',
 'BurningMan':'blockhead','WaterLock':'pipe main','MistysLongBonyRoad':'Misty_body Misty_leg Misty_arm',
 'ProductLauncher':'container fuelLine2 zlauncher','SecondHandSmoke':'match stacks','SuperFuseChallengeTime':'bone wheel',
 'ThirdWheel':'lever wheel3 wires1 main_05','YouHaveToExplodeTheHead':'body b1 b2','RedCarpet':'lever platform',
 'VolcanicPercolatorDaySpa':'prettyFlower weed','HTInnovationCommittee':'p1','InfestyTheWorm':'p1 p2','WeatherVane':'vaneMain main',
 'ObservatoryObservationStation':'is_head is_f1 is_f2 is_f3 is_mid tcl tscp'}
 choices={'res/images/levelimages/'+n+'.png':'ISH' if n in featured else 'partagé' for n in featured+shared}
 choices.update({'res/levels/'+level+'/'+n+'.png':level for level,names in picked.items() for n in names.split()})
 audit=[];selected=[]
 for p in sorted(set(choices)|set(seen)):
    if p in base:continue
    if p not in d:continue
    q=d[p];w,h=int(q['w']),int(q['h'])
    why='candidat'
    if re.search(r'blur|scanline|swirlmist|glow|shadow|lightshaft|/lf\d|cloud|/bg|blackcover|mask',p,re.I):why='diffusion, masque ou fond conservé'
    elif 'font' in p or q['locale'] not in ('','-','none','neutral','base','und'):why='typographie ou localisation'
    elif p not in choices:why='hors sélection'
    elif p not in seen and not p.endswith('pipe_bend_br_ISH.png'):why='sans lot repéré'
    elif q['copies_rgba8']!='1':why='identité ambiguë'
    elif w*h*16>16*2**20 or max(w,h)>2048:why='limite individuelle'
    elif int(q['atlas_quads']or 0) and (2*w+2>512 or 2*h+2>1024):why='atlas trop grand'
    if why=='candidat':selected.append(p)
    audit.append(dict(path=p,famille=choices.get(p,q['family']),decision=why,scenes=' '.join(sorted(seen[p])),sansChangement=' '.join(sorted(n for n in seen[p] if a[n]==3)),lots=sum(1 for r in families if r['scene'] in seen[p]),avant07=sum(int(r['outside8'])for r in before if r['name'] in seen[p]),cout08=' '.join(r['economiePic']for r in cost if r['sans']==q['family']),octets2x=w*h*16))
 if export:save('selection.csv',audit)
 print(len(selected),sum(int(d[p]['w'])*int(d[p]['h'])*16 for p in selected)//1024,collections.Counter(r['decision']for r in audit),flush=True)
 return [d[p] for p in selected]
def make(dest,write=False,*,source=None,basezip=B,records=None):
 selected=select(write)
 inp=source or next(P().glob('*.ipa'))
 assert hashlib.file_digest(inp.open('rb'),'sha256').hexdigest()=='0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835'
 assert sha(basezip.read_bytes())=='a924b8951dae4708f53050f601725138d453beb4a11bf68b1b3ca212b44a3246'
 pal=list(records) if records is not None else json.loads(P('evidence/v07/palette.json').read_text())
 assert len(pal)==71
 with zipfile.ZipFile(inp) as ipa,zipfile.ZipFile(basezip) as base,zipfile.ZipFile(dest,'x')as z:
    def put(name,data):
        z.writestr(zipfile.ZipInfo(name),data,compress_type=zipfile.ZIP_DEFLATED,compresslevel=6)
    idx=base.read('index.tsv').decode().splitlines()[1:]
    for k,v in enumerate(pal):
        member='objects/'+v['sha']
        put(member,base.read(member))
    for r in selected:
        raw=ipa.read(r['member']);assert sha(raw)==r['sha256']
        w,h=map(int,(r['w'],r['h']))
        im=Image.open(io.BytesIO(raw));assert im.size==(w,h)
        img=resized(im,2)
        assert (img[:,:,:3]<=img[:,:,3:]).all()
        v=img.tobytes();digest=sha(v)
        assert digest not in {e['sha']for e in pal}
        put('objects/'+digest,v)
        idx.append('\t'.join([r['path'],r['sha256'],str(w),str(h),'2',digest]))
        pal.append(dict(key=len(pal),path=r['path'],w=w,h=h,scale=2,atlas=bool(int(r['atlas_quads']or 0)),bytes=len(v),zip=z.infolist()[-1].compress_size,sha=digest,family=r['family'],display=r['avd_max_1080'],sessions=r['avd_scenes']))
    head='WOG105-GL1-RGBA8-PM-1\tAtelier 105 Etendu\t0.9\tprivate-local'
    z.writestr(zipfile.ZipInfo('index.tsv'),('\n'.join([head]+idx)+'\n').encode())
    keys='\n'.join(s.rsplit('\t',2)[0]for s in idx)+'\n'
    print('objects',len(pal),'bytes',sum(q['bytes'] for q in pal))
    if write:
        (E/'palette.json').write_text(json.dumps(pal,indent=1,ensure_ascii=False),encoding='utf8')
        P('v09/app/hd-keys.tsv').write_text(keys,encoding='utf8',newline='\n')
    else:assert P('v09/app/hd-keys.tsv').read_text()==keys
 print(sha(dest.read_bytes()),dest.stat().st_size)
if __name__=='__main__':
 if 'inspect' in sys.argv:select()
 elif 'init' in sys.argv:make(out,True)
 else:make(P(sys.argv[1]))



