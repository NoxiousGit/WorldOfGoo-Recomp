from pathlib import Path as P
import sys
sys.path.insert(0,str(P('v093').resolve()))
import build093
from build093 import build092,surface,pages
def register(s):
    x='if(pthread_equal(hd06::owner08,pthread_self()))scenery08::decoded'
    assert s.count(x)==1
    return s.replace(x,'scenery08::identifyHUD(file,rgba,w,h);'+x)
def production():
    build092.app=P('v094/app')
    s=register(build093.production()).replace('work/v093','work/v094').replace('v092/app','v094/app').replace('0.9.3','0.9.4').replace('versionCode="12"','versionCode="13"')
    return s.replace("paths=[P('v093/build093.py')","paths=[P('v094/build094.py'),P('v093/build093.py')")
def fixture():
    return register(build093.fixture()).replace("work/v093/controlled","work/v094/controlled").replace('work/v092/auto-src','work/v094/auto').replace('Probe093.apk','Probe094.apk')
if __name__=='__main__':
    assert __debug__ and set(sys.argv[1:])<={'--lab','--avd','--repeat','--fixture'}
    if '--fixture' in sys.argv:assert '--lab'in sys.argv and '--avd'in sys.argv
    exec(compile(fixture()if '--fixture'in sys.argv else production(),'build094','exec'))
