"""Decode the pinned image's 64-bit absolute Objective-C metadata before linking."""
from pathlib import Path
import json,struct,hashlib
from linkage import IMAGE_HASH,tables
BASE=1<<32
def extract():
    data=Path('work/arm64').read_bytes()
    if hashlib.sha256(data).hexdigest()!=IMAGE_HASH:raise ValueError('unexpected image')
    reb,bind,_,_=tables(Path('work/link').read_text().splitlines())
    sections=json.loads(Path('evidence/inventory.json').read_text())['arm64']
    if sections['main']!=0x7aec:raise ValueError('LC_MAIN')
    def word(p):return struct.unpack_from('<I',data,p)[0]
    def ptr(p):
        q=struct.unpack_from('<Q',data,p)[0]
        if not q:return 0
        if p not in reb or not BASE<=q<BASE+0x15c000:raise ValueError(hex(p))
        return q-BASE
    def text(p):
        if not 0xebba4<=p<0x117428:raise ValueError(hex(p))
        return data[p:data.index(b'\0',p)].decode()
    def addresses(key):
        va,n,start=sections['sections']['__DATA,__objc_'+key]
        if va!=BASE+start or n%8:raise ValueError(key)
        return range(start,start+n,8)
    def items(start,size):
        if not start:return []
        n=word(start+4)
        if word(start)&~3!=size or n>1000:raise ValueError(hex(start))
        return range(start+8,start+8+size*n,size)
    def methods(ro):
        result={}
        for p in items(ptr(ro+32),24):
            name=text(ptr(p));imp=ptr(p+16)
            if name in result or imp%4 or not 0x7aec<=imp<0xea4f4:raise ValueError(name)
            result[name]=dict(imp=imp,encoding=text(ptr(p+8)))
        return result
    classes={}
    early=[ptr(p) for p in addresses('nlclslist')]
    listed=[ptr(slot) for slot in addresses('classlist')]
    for q in dict.fromkeys(early+listed):
        meta=ptr(q);ro=ptr(q+32);name=text(ptr(ro+24))
        parent=bind[q+8][0].split('$_')[1] if q+8 in bind else None
        if not parent and (name!='__ARCLite__' or ptr(q+8)):raise ValueError(name)
        ivars={}
        for p in items(ptr(ro+48),32):
            ref=ptr(p)
            ivars[text(ptr(p+8))]=dict(encoding=text(ptr(p+16)),size=word(p+28),offset=word(ref),ref=ref)
        classes[name]=dict(address=q,meta=meta,parent=parent,start=word(ro+4),size=word(ro+8),
                           load=q in early,ivars=ivars,instance=methods(ro),static=methods(ptr(meta+32)))
    return dict(sha256=IMAGE_HASH,entry=sections['main'],classes=classes,
                selectors={hex(p):text(ptr(p)) for p in addresses('selrefs')})
if __name__=='__main__':
    meta=extract()
    Path('evidence/strict/objc.json').write_text(json.dumps(meta,indent=2))
    for k,c in meta['classes'].items():
        print(k,hex(c['address']),c['parent'],c['start'],c['size'],c['load'])
        print({n:t['offset'] for n,t in c['ivars'].items()})
        for typ in ('static','instance'):
            print(' '.join(f"{s}={v['imp']:x}" for s,v in c[typ].items())[:720])
