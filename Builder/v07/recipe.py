"""Finite, local-only study. No generative retouch, no game logic."""
from pathlib import Path as P
from hashlib import sha256
import numpy as np,zipfile,csv,json,io
from PIL import Image
ROOT=P('evidence/v06')
targets={
 'images/levelimages':'bush_fg1a bush_leafy_1 bush_leafy_1b hill_fg1a tree_stripe1 tree_sil_1 pipe_horiz pipe_bend_bl pipe_bend_br pipe_bend_tl pipe_bend_tr pipeCap pipeCap_closed sky_blue2a sky_pissyellowstripes lightShaft1 signpost_brown signpost_gray levelMarkerA_up gear1 bgVeggies',
 'levels/MapWorldView':'title_WORLD title_GOO title_OF ii_c1_up ii_c2_disabled ii_c3_disabled ii_c4_disabled ii_wogc_disabled globe_shadow mm_credits_up mm_profiles_up',
 'levels/island1':'bg fireBg fireRafter main pipecon1 title.fr',
 'levels/IslandUi':'zoomout_up',
 'levels/GoingUp':'tutorialPost.fr',
 'levels/EconomicDivide':'cliff_left cliff_right',
 'levels/HangLow':'icebridge1 iceplatform1 iceplatform2 bg',
 'balls/common':'body spring_goo',
 'balls/common_albino':'body',
 'balls/generic':'eye_glass_1 eye_glass_2 eye_glass_3 hilite16 hilite8 pupil1 dragmarker_80_p1',
 'images/fx':'fx_leaf1 fx_leaf2 fx_leaf3 fx_leaf4 fx_leaf5',
 'images':'uiMenu uiRetry levelarrow chainlink islandicon_1 continue_up.fr Tank_bg Tank_fg',
 'movie/eol_1_in':'collectionTank_fg pipeSeg'
}
def resized(im,s):
    # Lanczos on linear coverage and associated channels in the game's byte space.
    # Restrict tiny lobes to neighbourhood extrema. Never sharpen an alpha edge.
    a=np.asarray(im.convert('RGBA'),np.float32)
    a[:,:,:3]*=a[:,:,3:]/255.
    h,w=a.shape[:2]; out=np.empty((h*s,w*s,4),np.uint8)
    for c in range(4):
        u=a[:,:,c]
        v=np.asarray(Image.fromarray(u).resize((w*s,h*s),Image.Resampling.LANCZOS))
        x=np.floor((np.arange(w*s)+.5)/s-.5).astype(int)
        y=np.floor((np.arange(h*s)+.5)/s-.5).astype(int)
        corners=[u[(y[:,None]+j).clip(0,h-1),(x+i).clip(0,w-1)] for j in range(2) for i in range(2)]
        out[:,:,c]=np.rint(np.clip(v,np.minimum.reduce(corners),np.maximum.reduce(corners))).clip(0,255)
    np.minimum(out[:,:,:3],out[:,:,3:],out=out[:,:,:3])
    return out
def generate(dest,source=None,inventory_root=ROOT,materialize=True):
    inventory={r['path']:r for r in csv.DictReader((inventory_root/'graphics.csv').open(encoding='utf-8-sig'))}
    selected=['res/'+root+'/'+x+'.png' for root,items in targets.items() for x in items.split()]
    assert set(selected)<=set(inventory) and len(selected)==len(set(selected))<=96
    with zipfile.ZipFile(source or next(P('.').glob('*.ipa'))) as ipa,zipfile.ZipFile(dest,'w') as z:
        entries=[]; keys=[];seen=set();size=0;meta=[]
        for p in selected:
            r=inventory[p];w,h=int(r['w']),int(r['h'])
            assert r['copies_rgba8']=='1' and r['draws_linked']!='' and int(r['quads_texture_enabled'] or 0)>0,p
            raw=ipa.read(r['member']);assert sha256(raw).hexdigest()==r['sha256']
            im=Image.open(io.BytesIO(raw));assert im.size==(w,h)
            atlas=bool(int(r['atlas_quads'] or 0))
            factor=4 if not atlas and max(w,h)<360 and float(r['avd_max_1080'] or 0)>2.45 and 'leafy' in p else 2
            pixels=resized(im,factor).tobytes();digest=sha256(pixels).hexdigest()
            assert digest not in seen and len(pixels)<=16*2**20,p
            seen.add(digest);size+=len(pixels)
            key='\t'.join(r[f] for f in ['path','sha256','w','h'])
            keys.append(key);entries.append(f'{key}\t{factor}\t{digest}')
            z.writestr(zipfile.ZipInfo('objects/'+digest),pixels,compress_type=zipfile.ZIP_DEFLATED,compresslevel=6)
            meta.append(dict(key=len(meta),path=p,w=w,h=h,scale=factor,atlas=atlas,bytes=len(pixels),zip=z.infolist()[-1].compress_size,sha=digest,family=r['family'],display=r['avd_max_1080'],sessions=r['avd_scenes']))
        index='WOG105-GL1-RGBA8-PM-1\tAtelier 105\t0.7\tprivate-local\n'+'\n'.join(entries)+'\n'
        assert size<80*2**20
        z.writestr(zipfile.ZipInfo('index.tsv'),index.encode())
    if not materialize:return keys,meta
    P('v07/app/hd-keys.tsv').write_text('\n'.join(keys)+'\n',encoding='utf8',newline='\n')
    P('evidence/v07/palette.json').write_text(json.dumps(meta,ensure_ascii=False,indent=1),encoding='utf8')
    print(len(keys),len(index),size,dest.stat().st_size,sha256(dest.read_bytes()).hexdigest())
if __name__=='__main__':generate(P('work/v07/Atelier-105.zip'))
