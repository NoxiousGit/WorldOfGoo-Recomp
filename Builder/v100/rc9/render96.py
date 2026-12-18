"""Static ARM64 presentation relocation. Input image is immutable.

The original visibility branches, draw order and camera math remain native.
Only render call sites consume the display's conservative clip rectangle.
Simulation callers of the shared camera predicate retain the original target.
"""
from pathlib import Path as P
import hashlib,struct,json
IMAGE_SHA='21063717b20d55dabe5af90af2f4f47437c596a64f9a7be782e066c564db793d'
SITES={0x1f014:'circle',0x24b00:'circle',0x72e3c:'circle',
       0x2638c:'left',0x26398:'right',0x263a4:'vertical',
       0x26338:'tiles',0xd0fb0:'ink'}

def generate(out):
 b=P('work/arm64').read_bytes();assert hashlib.sha256(b).hexdigest()==IMAGE_SHA
 s=['.section .wog,"ax",%progbits','.balign 16384','.hidden guest','.global guest','guest:']
 start=0
 for pc,kind in sorted(SITES.items()):
  s += [f'.incbin "work/arm64",{start},{pc-start}',f'b render96_{pc:x}']
  start=pc+4
 s += [f'.incbin "work/arm64",{start},{0x11c000-start}',
       '.section .wdata,"aw",%progbits','.balign 16384','.hidden globals','.global globals','globals:',
       '.incbin "work/arm64",0x11c000,0x10000','.space 0x30000','.text','.hidden render96_margin','.hidden render96_pixels']
 for pc,kind in sorted(SITES.items()):
  s += ['.balign 4',f'render96_{pc:x}:']
  # Original BL sites use a B into the veneer: establish the original LR.
  if kind in ('circle','ink'):s += [f'adrp x30, guest+{pc+4}',f'add x30,x30,:lo12:guest+{pc+4}']
  if kind=='circle':
   s += ['mov v2.16b,v1.16b','adrp x16,render96_margin','ldr s3,[x16,:lo12:render96_margin]',
         'fadd s1,s1,s3','b guest+0xcb200']
   continue
  if kind=='ink':
   # Width is used only by the visibility test; glyph metrics/alignment unchanged.
   s += ['stp x29,x30,[sp,#-16]!','bl guest+0xd1248','adrp x16,render96_pixels',
         'ldr w16,[x16,:lo12:render96_pixels]','add w0,w0,w16','ldp x29,x30,[sp],#16','ret']
   continue
  if kind=='left':
   s += ['fadd s2,s0,s1','adrp x16,render96_margin','ldr s3,[x16,:lo12:render96_margin]','fadd s2,s2,s3']
  elif kind=='right':
   s += ['scvtf s1,w22','adrp x16,render96_margin','ldr s3,[x16,:lo12:render96_margin]','fadd s1,s1,s3']
  elif kind=='vertical':s += ['scvtf s1,w22','fmov s2,w8']
  elif kind=='tiles':
   s += ['fcvtzs w23,s0','adrp x16,render96_margin','ldr s3,[x16,:lo12:render96_margin]',
         'fdiv s3,s3,s12','fcvtps w16,s3','scvtf s3,w16','fmul s3,s3,s12',
         'ldr s4,[sp,#0x10]','fsub s4,s4,s3','str s4,[sp,#0x10]','add w23,w23,w16,lsl #1']
  s += [f'b guest+{pc+4}']
 path=out/'render96.S';path.write_text('\n'.join(s)+'\n')
 (out/'render96-sites.json').write_text(json.dumps({hex(k):dict(kind=v,original=b[k:k+4].hex())for k,v in SITES.items()},indent=2)+'\n')
 return path

def audit(original,linked,segments,layout,names,base,alignment,ordinary):
 # Check placement against the original after accounting for precisely eight
 # declared branch relocations. No other original code/data byte may differ.
 data=bytearray(original)
 assert hashlib.sha256(original).hexdigest()==IMAGE_SHA
 table=struct.unpack_from('<Q',linked,40)[0];entry,count,index=struct.unpack_from('<HHH',linked,58)
 headers=[struct.unpack_from('<IIQQQQIIQQ',linked,table+i*entry)for i in range(count)]
 symbols={}
 for h in headers:
  if h[1]!=2:continue
  strings=headers[h[6]];pool=linked[strings[4]:strings[4]+strings[5]]
  for at in range(h[4],h[4]+h[5],h[9]):
   name,info,other,section,value,size=struct.unpack_from('<IBBHQQ',linked,at)
   symbols[pool[name:].split(b'\0',1)[0].decode()]=value
 load=next(s for s in layout if s.va<=base and base+0x11c000<=s.va+s.size)
 for pc in SITES:
  offset=load.file+base-load.va+pc
  word=struct.unpack_from('<I',linked,offset)[0]
  assert word&0xfc000000==0x14000000,hex(pc)
  delta=word&0x3ffffff
  if delta&0x2000000:delta-=0x4000000
  destination=base+pc+4*delta
  assert destination==symbols[f'render96_{pc:x}'],hex(pc)
  data[pc:pc+4]=linked[offset:offset+4]
 ordinary(data,linked,segments,layout,names,base,alignment)
