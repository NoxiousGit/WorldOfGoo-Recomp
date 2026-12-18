"""Pinned, private derivative. Compile only platform and display changes."""
import sys
from pathlib import Path as P
sys.path.insert(0,str(P('v091').resolve()))
from corrected import update,once
app=P('v092/app')
def surface():return (app/'surface.hpp').read_text(encoding='utf8')
def pages():return (app/'hd.hpp').read_text(encoding='utf8')
def production():
 s=update().replace("work/v091b","work/v092").replace('v09/app','v092/app')
 s=s.replace("WorldOfGoo-Recomp-0.9.1-arm64","WorldOfGoo-Recomp-0.9.2-arm64").replace('/    0.9.1   ','/    0.9.2   ')
 s=once(s,'versionCode="10"','versionCode="11"')
 s=once(s,'versionName="0.9.1"','versionName="0.9.2"')
 s=once(s,"paths=[P('v091/corrected.py')","paths=[P('v092/build092.py'),P('v091/corrected.py')")
 s=once(s,'native void phase09(boolean early);','native void phase09(boolean early,boolean detail);')
 s=once(s,'phase09(getIntent().getBooleanExtra("early",true));','phase09(getIntent().getBooleanExtra("early",true),getIntent().getBooleanExtra("detail",false));')
 s=once(s,'new Intent(this,Play.class).putExtra("early",','new Intent(this,Play.class).putExtra("detail",getIntent().getBooleanExtra("benchDetail",false)).putExtra("early",')
 return s
if __name__=='__main__':
 assert __debug__ and set(sys.argv[1:])<={'--lab','--repeat','--avd','--native'}
 exec(compile(production(),'v092/build092.py','exec'))
