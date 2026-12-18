"""Private RC9. The diagnostic paths are separate build recipes."""
from pathlib import Path as P
import sys
sys.path.insert(0,'v094')
sys.path.insert(0,'v100/rc9')
import build094
from build094 import surface,pages
app=P('v100/rc9/app')
def production(render=True):
 build094.build092.app=app
 s=build094.production().replace('v094/app',app.as_posix()).replace('work/v094','work/v100/rc9').replace('0.9.4','1.0-RC9').replace('versionCode="13"','versionCode="22"')
 build094.build092.app=app
 s=s.replace("paths=[P('v094/build094.py')","paths=[P('v100/rc9.py'),P('v100/rc9/render96.py'),P('v094/build094.py')")
 if render:
  s="from render96 import generate as generate96,audit as audit96\n"+s
  assert s.count("out/'platform.cpp','native/dispatch.S','native/image.S'")==1
  s=s.replace("out/'platform.cpp','native/dispatch.S','native/image.S'","out/'platform.cpp','native/dispatch.S',generate96(out)")
  assert s.count("audit_placement(guest,data,macho(guest)[0],elf(data),['__TEXT','__DATA'],0x40000,16384)")==1
  s=s.replace("audit_placement(guest,data,macho(guest)[0],elf(data),['__TEXT','__DATA'],0x40000,16384)","audit96(guest,data,macho(guest)[0],elf(data),['__TEXT','__DATA'],0x40000,16384,audit_placement)")
 needle='    for op,fn in dict(Enable='
 hooks='    platform=replace(platform,\'static FILE *openFile(\', \'#include "resource98.hpp"\\nstatic FILE *openFile(\')\n    platform=replace(platform,\'    return fopen(resolved,mode);\',\'    if(FILE* ui=resource98(resolved+strlen(root)+1))return ui;\\n    return fopen(resolved,mode);\')\n'
 assert s.count(needle)==1
 s=s.replace(needle,hooks+needle)
 s=s.replace("\'-Iv09/app\'",repr("-I"+app.as_posix())+",\'-Iv09/app\'")
 return s
if __name__=='__main__':exec(compile(production(),'RC9','exec'))
