"""Validate and prepare static, private same-ISA image fixups for build 105."""
from pathlib import Path
import collections, hashlib, json, re, struct, sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'generic'))
from arm64_image import macho, rebases, require
BASE = 1 << 32
START, END = 0x11c000, 0x12c000
TAG = 1 << 63
IMAGE_HASH = '21063717b20d55dabe5af90af2f4f47437c596a64f9a7be782e066c564db793d'
# Normalized LLVM 21.1 tables for this exact input, including duplicated weak rows.
TABLE_HASH = 'c01c2906fda7d5d938a34aa994edd4d826fa518a4c14a7e3a48da00a21c0d10d'
VTABLES = {
    '__ZTVN10__cxxabiv117__class_type_infoE':'Class',
    '__ZTVN10__cxxabiv120__si_class_type_infoE':'Single',
    '__ZTVN10__cxxabiv121__vmi_class_type_infoE':'Multiple',
}
WEAK = {'__ZdaPv','__ZdlPv','__Znam','__Znwm'}


def tables(lines):
    raw = set()
    binds, sections = {}, {}
    normalized = []
    counts = collections.Counter()
    table = None
    for line in lines:
        if line.endswith(' table:'):
            table = line[:-7]
        if not line.startswith('__DATA'):
            continue
        p = line.split()
        normalized.append(' '.join(p))
        slot = int(p[2],16) - BASE
        require(START <= slot <= END-8 and slot%8 == 0, 'invalid slot '+line)
        require(sections.setdefault(slot,p[1]) == p[1], 'section conflict '+line)
        counts[table] += 1
        if table == 'Rebase':
            require(p[3:] == ['pointer'] and slot not in raw, 'bad rebase '+line)
            raw.add(slot)
            continue
        if table == 'Bind':
            require(p[3]=='pointer' and (len(p)==7 or p[7:]==['(weak_import)']), line)
            add,lib,sym = int(p[4]),p[5],p[6]
        elif table == 'Lazy bind':
            require(len(p)==5 and p[1]=='__la_symbol_ptr', line)
            add,lib,sym = 0,p[3],p[4]
        elif table == 'Weak bind':
            require(p[3:5]==['pointer','0'] and p[5] in WEAK and
                    binds.get(slot)==(p[5],0,'libc++'), 'unmatched weak '+line)
            continue
        else:
            raise ValueError('unsupported table '+str(table))
        if add:
            require((lib,add)==('libc++',16) and sym in VTABLES and p[1] in ('__const','__data'),
                    'unclassified addend '+line)
        else:
            require(sym not in VTABLES, 'missing RTTI addend')
        require(binds.setdefault(slot,(sym,add,lib))==(sym,add,lib),'conflicting bind '+line)
    digest=hashlib.sha256('\n'.join(normalized).encode()).hexdigest()
    require(digest==TABLE_HASH, 'unexpected bind/rebase set, use LLVM NDK r29 and --weak-bind')
    return raw,binds,sections,counts


def fixups():
    raw,binds,_,_=tables(Path('work/link').read_text().splitlines())
    return sorted(raw-binds.keys()),binds


def type_graph(data,binds,local):
    """Parse only the three known Itanium RTTI object layouts in this image."""
    records={}
    external=set()
    for slot,(sym,add,lib) in binds.items():
        if not add:
            continue
        kind=VTABLES[sym]
        name_ptr=struct.unpack_from('<Q',data,slot+8)[0]
        start=(name_ptr & ~TAG)-BASE
        require(slot+8 in local and 0 < start < START, 'invalid RTTI name pointer')
        name=data[start:data.index(0,start,start+512)].decode('ascii')
        bases=[]
        if kind=='Single':
            bases.append(slot+16)
        if kind=='Multiple':
            flags,n=struct.unpack_from('<II',data,slot+16)
            require(1<=n<=8 and flags<=3, 'invalid VMI descriptor')
            bases.extend(slot+24+j*16 for j in range(n))
        descriptors=[]
        for ptr in bases:
            if ptr in binds:
                symbol,delta,dependency=binds[ptr]
                require(symbol.startswith('__ZTINSt3__1') and not delta and dependency=='libc++',
                        'unexpected external base')
                external.add(slot)
                descriptors.append(dict(external=symbol))
            else:
                base=struct.unpack_from('<Q',data,ptr)[0]-BASE
                require(ptr in local and base in binds and binds[base][0] in VTABLES, 'base outside graph')
                entry=dict(slot=hex(base))
                if kind=='Multiple':
                    offset_flags=struct.unpack_from('<q',data,ptr+8)[0]
                    entry.update(offset_or_vtable_index=offset_flags>>8,flags=offset_flags&255)
                descriptors.append(entry)
        records[slot]=dict(slot=hex(slot),library=lib,symbol=sym,addend=add,kind=kind,
                           name=name,apple_name_tag=bool(name_ptr&TAG),bases=descriptors)
    require(len(records)==231 and external=={0x128730,0x1287d0},'unexpected RTTI closure')
    def walk(slot,seen):
        require(slot not in seen,'cycle in RTTI')
        return all('slot' in b and walk(int(b['slot'],16),seen|{slot}) for b in records[slot]['bases'])
    for slot,v in records.items():
        v['closed']=walk(slot,set())
    require(sum(r['closed'] for r in records.values())==229,'changed stream base references')
    return records


ADAPTERS={}
def main():
    data=Path('work/arm64').read_bytes()
    require(hashlib.sha256(data).hexdigest()==IMAGE_HASH, 'wrong build')
    seg,streams=macho(data)
    raw,binds,sections,counts=tables(Path('work/link').read_text().splitlines())
    require(raw=={a-BASE for a,_ in rebases(streams[0],seg)}, 'rebase disagreement')
    text=Path('work/asm').read_text(encoding='utf8',errors='replace')
    regs=re.findall(r'^.*\b[wx]18\b.*$',text,re.M)
    require(not regs, 'x18 references '+str(regs[:3]))
    local=raw-binds.keys()
    graph=type_graph(data,binds,local)
    tagged={k+8 for k,r in graph.items() if r['apple_name_tag']}
    require(len(tagged)==34, 'unexpected name tag count')
    targets=[]
    for slot in sorted(local):
        ptr=struct.unpack_from('<Q',data,slot)[0]
        target=(ptr&~TAG)-BASE
        # Android libc++abi compares ordinary char pointers. The 34 high bits
        # are Apple's non-unique type name marker, never host pointer tags.
        require(0<=target<0x15c000 and bool(ptr&TAG)==(slot in tagged), 'invalid tagged rebase')
        targets.append((slot,target))
    init=struct.unpack_from('<13Q',data,0x11c948)
    require(all(0x11c948+8*j in local and 0x7aec<=p-BASE<0xea4f4 and p%4==0
                for j,p in enumerate(init)), 'bad initializer')
    sites=collections.Counter(re.findall(r'^\w+:\s+(bl|blr|br|b)\s',text,re.M))
    reports=Path('evidence/strict')
    reports.mkdir(parents=True,exist_ok=True)
    native=Path('native/runtime.cpp').read_text()
    adapters=set(re.findall(r'MAP\("([^"]+)"',native))
    plan=[]
    entries=[]
    for slot,(name,add,lib) in sorted(binds.items()):
        section=sections[slot]
        if add:
            policy=VTABLES[name]
        elif name in adapters:
            expected='libc++' if name.startswith('__Z') or name=='___dynamic_cast' else 'libSystem'
            require(lib==expected,'adapter provider mismatch '+name)
            policy='Adapter'
        elif section=='__la_symbol_ptr' or (section in ('__data','__const') and
                (name=='___cxa_pure_virtual' or name.startswith(('__ZN','__ZTv')))):
            policy='Stop'
        else:
            # Dormant Apple-only data and unresolved weak GOT entries stay null.
            # No callable sentinel is ever used as the address of an object.
            policy='Absent'
        entries_platform=ADAPTERS.get(name)
        if entries_platform:
            require(not add and lib==entries_platform,'platform provider mismatch '+name)
            policy='Platform'
        plan.append('{%d,%s,Binding::%s,%d},\n'%(slot,json.dumps(name),policy,add))
        entries.append(dict(slot=hex(slot),section=section,library=lib,symbol=name,addend=add,policy=policy))
    policies=collections.Counter(e['policy'] for e in entries)
    report=dict(arm64_sha256=IMAGE_HASH,table_sha256=TABLE_HASH,rows=counts,
                rebase_bind_overlap=len(raw & binds.keys()),rebases=len(local),bindings=len(entries),
                branches=sites,explicit_x18=regs,constructors=[hex(p-BASE) for p in init],
                policies=policies,apple_name_tags_normalized=len(tagged),
                dynamic_cast_stub_refs=text.count('symbol stub for: ___dynamic_cast'),
                rtti=list(graph.values()),imports=entries)
    (reports/'linkage.json').write_text(json.dumps(report,indent=2))
    print(len(targets),len(binds),policies)
    inc=('static const struct {unsigned slot, target;} rebases[]={\n'
          +''.join('{%d,%d},\n'%t for t in targets)+'};\n'
          +'enum class Binding : unsigned char {Class,Single,Multiple,Adapter,Stop,Absent,Platform};\n'
          +'static const struct {unsigned slot; const char *name; Binding kind; int add;} imports[]={\n'
          +''.join(plan)+'};\n'
          +'static const unsigned closedTypes[]={'
          +','.join(hex(s) for s,v in sorted(graph.items()) if v['closed'])+'};\n')
    Path('work/fix.inc').write_text(inc)

if __name__=='__main__':main()
