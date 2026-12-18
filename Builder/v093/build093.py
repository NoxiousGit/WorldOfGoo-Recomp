"""Private follow-up. Only the unmodified scalar pointer conversion is added."""
from pathlib import Path as P
import sys,hashlib
sys.path.insert(0,str(P('v092').resolve()))
import build092
from build092 import pages,surface
def platform(s):
    # The guest passes ordinary %p in the existing aligned stack slots. No flags,
    # length, width or precision, and no new write conversions are accepted.
    marker="        ++p;if(*p=='%')continue;"
    adapt=marker+"\n        if(*p=='p')continue;"
    old="    platform=read('platform.cpp')"
    assert s.count(old)==1 and P('native/platform.cpp').read_text().count(marker)==1
    return s.replace(old,old+'\n    platform=replace(platform,'+repr(marker)+','+repr(adapt)+')')
def production():
    s=platform(build092.production())
    s=s.replace('work/v092','work/v093').replace('0.9.2','0.9.3').replace('versionCode="11"','versionCode="12"')
    return s.replace("paths=[P('v092/build092.py')","paths=[P('v093/build093.py'),P('v092/build092.py')")
def fixture():
    src=P('work/v092/auto_build.py')
    recipe=platform(src.read_text()).replace("out=P('work/v092/autofit')","out=P('work/v093/controlled')").replace('Probe092.apk','Probe093.apk')
    assert 'diag=True' in recipe and "out=P('work/v093/controlled')"in recipe
    return recipe
if __name__=='__main__':
    assert __debug__ and set(sys.argv[1:])<={'--lab','--avd','--repeat','--fixture'}
    if '--fixture'in sys.argv:
        assert sys.argv[1:]==['--lab','--avd','--fixture']
        recipe=fixture()
    else:recipe=production()
    exec(compile(recipe,'v093/build093.py','exec'))
