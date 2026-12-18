"""Rebuild an isolated 0.9.1 with the tested 0.9 LAB submission order. Strictly no writes to 0.9."""
from pathlib import Path as P
from hashlib import sha256
import sys,json
def checked(name,sha):
 p=P(name)
 if sha256(p.read_bytes()).hexdigest()!=sha:raise ValueError(name)
 return p.read_text(encoding='utf8')
def once(s,a,b):
 if s.count(a)!=1:raise ValueError(a)
 return s.replace(a,b)
def surface():
 s=checked('v09/app/surface.hpp','1fd456a6ba3fe0fc230e5218d86b73834bc547f5016a38f17e6aed9b1f78b226')
 # Same state machine as --early in the sealed LAB. No change to the AVD,
 # low frequency path, presentation pulse, display link, or GL interpolation.
 s=once(s,'static bool early09;', 'static bool early09=true;')
 s=once(s,'#ifdef LAB\n#include <sys/timerfd.h>','#if !defined(LAB) && !defined(AVD)\nstatic constexpr bool early09=true;\n#endif\n#ifdef LAB\n#include <sys/timerfd.h>')
 for trigger in ['        // LAB alternative.', '                if(early09&&ready04', '            else if(pulseTime&&early09']:
    s=once(s,'#if defined(LAB) && !defined(AVD)\n'+trigger,'#ifndef AVD\n'+trigger)
 return once(s,'// LAB alternative.', '// Submit M now and E on the next free vertical sync.')
def recipe():
 s=checked('v09/build09.py','0912bf863715ce26e1a66e6fd160abb5222f67fd024ec31473e8a89bb43f2c4d')
 s=once(s,"out=P('work/v09')","out=P('work/v091')")
 s=once(s,"P('work/v09/repeat')","P('work/v091/repeat')")
 s=once(s,"    compose()\n","    compose()\n    (out/'surface.hpp').write_text(surface(),encoding='utf8')\n")
 s=once(s,"xml=(src/'AndroidManifest.xml').read_text()",'''xml=(src/'AndroidManifest.xml').read_text().replace('versionCode="9"','versionCode="10"').replace('versionName="0.9"','versionName="0.9.1"')''')
 s=once(s,'getBooleanExtra("early",false)','getBooleanExtra("early",true)')
 s=once(s,'getBooleanExtra("benchEarly",false)','getBooleanExtra("benchEarly",true)')
 s=once(s,"    run(jdk/'javac.exe'", """    # Only the displayed version number differs in the frozen launcher.
    path=next(p for p in sources if p.name=='Launcher.java')
    label=replace(path.read_text(encoding='utf8'),'/    0.9     ','/    0.9.1   ')
    (out/'Launcher.java').write_text(label,encoding='utf8')
    sources[sources.index(path)]=out/'Launcher.java'
    run(jdk/'javac.exe'""")
 s=once(s,"paths=[P('v09/build09.py')","paths=[P('v091/build091.py'),P('v09/build09.py')")
 return once(s,"'WorldOfGoo-Recomp-0.9-arm64.apk'","'WorldOfGoo-Recomp-0.9.1-arm64.apk'")
if __name__=='__main__':
 if not __debug__ or not set(sys.argv[1:])<={'--lab','--repeat','--native'}:raise ValueError('flags')
 exec(compile(recipe(),'v09/build09.py','exec'))
